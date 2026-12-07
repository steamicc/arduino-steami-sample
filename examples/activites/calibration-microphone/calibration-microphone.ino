// Activité « Calibrer le microphone » : portage du programme MicroPython
// activites/calibration-microphone de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/blob/main/examples/activites/calibration-microphone/main.py
//
// Le croquis affiche le niveau sonore estimé par le microphone, en dB SPL, toutes les
// 200 ms. Un sonomètre (une application de téléphone suffit) donne la référence. Après
// un appui sur MENU, le croquis fait la moyenne du niveau pendant 5 secondes ; A et B
// règlent ensuite la valeur lue sur le sonomètre (pas de 1 dB), MENU la valide. Le
// croquis affiche l'écart (écart = mesure - référence), puis le niveau corrigé en continu
// (niveau corrigé = mesure - écart). MENU recommence la mesure.
//
// La source sonore compte beaucoup. Jouer sur un haut-parleur un bruit filtré sur un
// tiers d'octave autour de 1 kHz : un sonomètre de téléphone mesure souvent en dB(A), et
// la pondération A change ce son de moins de 1 dB. Éviter un son pur : les réflexions de
// la salle changent son niveau de plusieurs dB à quelques centimètres près. Le son doit
// dépasser d'au moins 15 dB le bruit de la salle, et le téléphone doit être tout contre le
// microphone de la carte. Garder le même son pendant la mesure.
//
// Les niveaux sont des estimations, sans étalonnage : ils viennent de la sensibilité de
// la fiche technique du microphone.
//
// Le croquis retire du niveau la calibration que la carte a peut-être enregistrée (clé mi
// de la zone de configuration, que la bibliothèque applique d'elle-même) : il dit au
// démarrage si elle existe, et mesure le microphone seul. Il ne modifie rien sur la
// carte. Pour enregistrer une calibration, l'exemple calibrate_microphone de la
// bibliothèque STeaMi le fait. Moniteur série à 115200 bauds.

#include <SteamiBoard.h>
#include <SteamiButtons.h>
#include <SteamiConfig.h>
#include <SteamiMicrophone.h>
#include <SteamiScreen.h>
#include <math.h>

const uint16_t FENETRE_MS = 200;  // un niveau par fenêtre, comme un sonomètre
const uint32_t DUREE_MS = 5000;   // durée de la moyenne
const float PAS_DB = 1.0f;        // pas de réglage de la référence

SteamiScreen ecran;
SteamiButtons boutons;
SteamiMicrophone micro;
float decalageEnregistre = 0.0f;
float ecart = NAN;

// --- Affichage de lignes centrées (show_lines du programme MicroPython) ----

// Vrai si le texte, centré, haut de h pixels à partir de la ligne y, tient dans le
// cercle de l'écran.
bool dansLeCercle(const String& texte, int y, int h) {
  long cy = ecran.centerY();
  long dy = max(labs(y - cy), labs(y + h - 1 - cy));
  long w = ecran.textWidth(texte.c_str());
  long r = ecran.radius();
  return w * w + 4 * dy * dy <= 4 * r * r;
}

// Dessine n lignes centrées, empilées au milieu de l'écran. ecart : espace entre deux
// lignes, en huitièmes de la hauteur du texte ; sur l'écran rond, il diminue jusqu'à 0
// pour que toutes les lignes tiennent dans le cercle.
void afficherLignes(const String lignes[], int n, int ecart = 2) {
  int h = ecran.textHeight();
  int pas = h;
  int haut = 0;
  for (int g = ecart; g >= 0; g--) {
    pas = h + h * g / 8;
    haut = (ecran.height() - (n - 1) * pas - h) / 2;
    bool tout = true;
    for (int i = 0; i < n && tout; i++) {
      tout = dansLeCercle(lignes[i], haut + i * pas, h);
    }
    if (tout) {
      break;
    }
  }
  for (int i = 0; i < n; i++) {
    const char* t = lignes[i].c_str();
    ecran.text(t, (ecran.width() - ecran.textWidth(t)) / 2, haut + i * pas);
  }
}

// Efface l'écran, dessine les lignes et l'affiche.
void afficher(const String lignes[], int n) {
  ecran.clear();
  afficherLignes(lignes, n);
  ecran.show();
}

// Texte de v avec `decimales` décimales, précédé de son signe si `avecSigne`. Une valeur
// qui s'arrondit à zéro s'écrit « 0.000 » ou « +0.000 », jamais « -0.000 ».
String nombre(float v, int decimales, bool avecSigne = false) {
  String texte = String(v, decimales);
  if (texte.startsWith("-") && texte.toFloat() == 0) {
    texte.remove(0, 1);
  }
  return (avecSigne && !isnan(v) && !texte.startsWith("-") ? "+" : "") + texte;
}

// Texte d'une valeur de nbPas pas, avec son unité.
String texteValeur(long nbPas, float pas, const char* unite, int decimales) {
  float valeur = nbPas * pas;
  String texte = decimales == 0 ? String(lroundf(valeur)) : String(valeur, decimales);
  return texte + " " + unite;
}

// Fait régler une valeur aux boutons : A retire pas, B ajoute pas, MENU valide. La valeur
// part de depart ; elle est gardée comme un nombre entier de pas, pour que 0,1 ajouté
// trois fois donne bien 0,3.
float saisirValeur(const char* titre, float depart, float pas, const char* unite,
                   int decimales) {
  long nbPas = lroundf(depart / pas);
  while (true) {
    String lignes[] = {titre, texteValeur(nbPas, pas, unite, decimales), "A- B+ MENU ok"};
    afficher(lignes, 3);
    SteamiButton touche = boutons.waitForPress();
    if (touche == SteamiButton::A) {
      nbPas--;
    } else if (touche == SteamiButton::B) {
      nbPas++;
    } else if (touche == SteamiButton::MENU) {
      return nbPas * pas;
    }
  }
}

// --- Mesures ------------------------------------------------------------------

// Niveau du microphone seul, en dB SPL (estimation), ou NAN.
float lire() { return micro.read() - decalageEnregistre; }

float moyenne5s() {
  float somme = 0;
  int compte = 0;
  uint32_t debut = millis();
  while (millis() - debut < DUREE_MS) {
    if (micro.levelReady()) {
      float niveau = lire();
      if (!isnan(niveau)) {
        somme += niveau;
        compte++;
      }
    }
    delay(10);
  }
  return compte > 0 ? somme / compte : NAN;
}

void setup() {
  Serial.begin(115200);
  // L'écran d'abord : son image demande un grand bloc de mémoire.
  ecran.begin();
  boutons.begin();

  if (!micro.begin()) {
    Serial.print("Pas de microphone : ");
    Serial.println(micro.error());
    String l[] = {"Pas de", "microphone"};
    afficher(l, 2);
    while (true) {
      delay(1000);
    }
  }
  micro.setWindow(FENETRE_MS);

  SteamiConfig* config = Steami.config();
  MicrophoneCalibration enregistree;
  if (config != nullptr && config->getMicrophoneCalibration(enregistree)) {
    decalageEnregistre = enregistree.offset;
    Serial.print("Calibration enregistrée sur la carte : ");
    if (decalageEnregistre >= 0) {
      Serial.print("+");
    }
    Serial.print(decalageEnregistre, 1);
    Serial.println(" dB.");
    Serial.println("Ce programme la retire : il mesure le microphone seul.");
    String cal[] = {"Calibration", "enregistree", "non appliquee"};
    afficher(cal, 3);
    delay(2000);
  } else {
    Serial.println("Aucune calibration du microphone n'est enregistrée sur la carte.");
  }

  String l[] = {"Microphone", "MENU : mesurer"};
  afficher(l, 2);
  Serial.println("Jouer le son de référence, puis appuyer sur MENU.");
}


void loop() {
  if (boutons.wasPressed(SteamiButton::MENU)) {
    String attente[] = {"Mesure 5 s", "garder le son"};
    afficher(attente, 2);
    float m = moyenne5s();
    if (isnan(m)) {
      Serial.println("Aucun niveau mesuré : rien à comparer.");
      String l[] = {"Aucun niveau", "mesure"};
      afficher(l, 2);
      delay(2000);
      return;
    }
    Serial.print("Mesure moyenne : ");
    Serial.print(m, 1);
    Serial.println(" dB SPL");
    float reference = saisirValeur("Sonometre", roundf(m), PAS_DB, "dB", 0);
    ecart = m - reference;
    Serial.print("Mesure ");
    Serial.print(m, 1);
    Serial.print(" dB, référence ");
    Serial.print(lroundf(reference));
    Serial.print(" dB : écart = ");
    Serial.print(nombre(ecart, 1, true));
    Serial.println(" dB.");
    String l[] = {"Ecart (dB)", nombre(ecart, 1, true)};
    afficher(l, 2);
    delay(3000);
  }

  if (micro.levelReady()) {
    float niveau = lire();
    if (!isnan(niveau)) {
      if (isnan(ecart)) {
        String l[] = {"Mesure (dB)", String(niveau, 1), "MENU : mesurer"};
        afficher(l, 3);
      } else {
        String l[] = {"Mesure " + String(niveau, 1), "Corrige (dB)", String(niveau - ecart, 1),
                      "MENU : refaire"};
        afficher(l, 4);
      }
    }
  }
  delay(10);
}
