// Activité « Calibrer le capteur de température » : portage du programme MicroPython
// activites/calibration-temperature de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/blob/main/examples/activites/calibration-temperature/main.py
//
// Le croquis affiche la température du capteur de la carte, moyennée sur les 10
// dernières secondes. Un thermomètre posé à côté de la carte donne la référence : après
// un appui sur MENU, A et B règlent sa valeur (pas de 0,1 °C), MENU la valide. Le croquis
// affiche l'écart (écart = mesure - référence), puis la valeur corrigée en continu
// (valeur corrigée = mesure - écart).
//
// Pour le lycée, un second appui sur MENU, une fois la carte et le thermomètre placés
// dans un lieu nettement plus chaud ou plus froid (au moins 5 °C d'écart), donne un
// second point : le croquis calcule alors un gain et un décalage, valeur corrigée =
// mesure x gain + décalage. Un troisième appui recommence avec un seul point.
//
// Attendre une dizaine de minutes avant de mesurer, carte et thermomètre loin d'une
// main, d'une lampe ou d'un ordinateur. La carte chauffe : son capteur mesure la carte,
// plus chaude que l'air de quelques degrés. L'écart trouvé contient cet échauffement ; il
// ne vaut que pour la même utilisation de la carte (écran allumé, radio, alimentation).
//
// Le croquis lit le capteur par son pilote (BME280 sur une V1c, WSEN-HIDS sur une V1a ou
// une V1b), sans la calibration que la carte a peut-être enregistrée (clé tc de la zone de
// configuration) : il dit au démarrage si elle existe, et mesure quand même l'écart du
// capteur seul. Il ne modifie rien sur la carte. Pour enregistrer la correction, le
// croquis d'enseignant activites/calibration-temperature-reference le fait. Moniteur
// série à 115200 bauds.

#include <SteamiBME280.h>
#include <SteamiBoard.h>
#include <SteamiButtons.h>
#include <SteamiConfig.h>
#include <SteamiScreen.h>
#include <SteamiWsenHids.h>
#include <math.h>
#include <string.h>

const int NB_MESURES = 10;        // mesures de la moyenne glissante, une par seconde
const uint32_t PERIODE_MS = 1000;
const float PAS_C = 0.1f;         // pas de réglage de la référence
const float ECART_MIN_C = 5.0f;   // écart minimal entre les deux points du lycée

SteamiScreen ecran;
SteamiButtons boutons;
SteamiBME280* bme = nullptr;      // V1c
SteamiWsenHids* hids = nullptr;   // V1a, V1b
const char* nom = STEAMI_CONFIG_SENSOR_BME280;

float mesures[NB_MESURES];
int nbMesures = 0;
float points[2][2];  // (mesure, référence), un ou deux
int nbPoints = 0;
float gain = 1.0f;
float decalage = 0.0f;  // valeur corrigée = mesure x gain + décalage
uint32_t dernier = 0;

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

// --- Calculs (module calibration.py du programme MicroPython) ---------------

// Moyenne des valeurs qui ne sont pas NAN ; NAN s'il n'y en a aucune.
float moyenne(const float valeurs[], int n) {
  float somme = 0;
  int compte = 0;
  for (int i = 0; i < n; i++) {
    if (!isnan(valeurs[i])) {
      somme += valeurs[i];
      compte++;
    }
  }
  return compte > 0 ? somme / compte : NAN;
}

// Gain et décalage tels que mesure x gain + décalage = référence, aux deux points. Faux
// quand une valeur est NAN ou quand les deux mesures sont à moins de ecartMin l'une de
// l'autre (le gain serait absurde).
bool deuxPoints(float m1, float r1, float m2, float r2, float ecartMin, float& gain,
                float& decalage) {
  if (isnan(m1) || isnan(r1) || isnan(m2) || isnan(r2) || fabsf(m2 - m1) < ecartMin) {
    return false;
  }
  gain = (r2 - r1) / (m2 - m1);
  decalage = r1 - gain * m1;
  return true;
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

float lire() {
  if (bme != nullptr) {
    return bme->temperature();
  }
  return hids->temperature();
}

float corriger(float mesure) { return mesure * gain + decalage; }

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();

  // Le capteur de référence de la carte, lu par son pilote partagé (sans la calibration).
  if (Steami.release() == SteamiRelease::V1C) {
    bme = Steami.bme280();
  } else {
    nom = STEAMI_CONFIG_SENSOR_WSEN_HIDS;
    hids = Steami.wsenHids();
  }
  if (bme == nullptr && hids == nullptr) {
    Serial.print("Pas de capteur de température : le ");
    Serial.print(nom);
    Serial.println(" ne répond pas.");
    String l[] = {"Pas de capteur", "de temperature"};
    afficher(l, 2);
    while (true) {
      delay(1000);
    }
  }

  SteamiConfig* config = Steami.config();
  TemperatureCalibration enregistree;
  const char* cle = nom;
  bool trouvee = config != nullptr && config->getTemperatureCalibration(nom, enregistree);
  bool neutre = !trouvee || (enregistree.gain == 1.0f && enregistree.offset == 0.0f);
  if (neutre && config != nullptr && strcmp(nom, STEAMI_CONFIG_SENSOR_WSEN_HIDS) == 0) {
    // Ancienne clé, que la carte applique encore au WSEN-HIDS quand l'entrée wsen_hids
    // manque ou est neutre (gain 1, décalage 0).
    TemperatureCalibration ancienne;
    if (config->getTemperatureCalibration(STEAMI_CONFIG_SENSOR_HTS221, ancienne)) {
      cle = STEAMI_CONFIG_SENSOR_HTS221;
      enregistree = ancienne;
      trouvee = true;
    }
  }
  if (trouvee) {
    Serial.print("Calibration enregistrée (");
    Serial.print(cle);
    Serial.print(") : gain=");
    Serial.print(enregistree.gain, 4);
    Serial.print(" décalage=");
    Serial.print(enregistree.offset, 2);
    Serial.println(" °C.");
    Serial.println("Ce programme ne l'applique pas : il mesure le capteur seul.");
    String cal[] = {"Calibration", "enregistree", "non appliquee"};
    afficher(cal, 3);
    delay(2000);
  } else {
    Serial.print("Aucune calibration de température n'est enregistrée pour le ");
    Serial.print(nom);
    Serial.println(" sur la carte.");
  }
  Serial.println("La carte chauffe : son capteur mesure la carte, plus chaude que l'air.");
  dernier = millis() - PERIODE_MS;
}

void loop() {
  if (millis() - dernier >= PERIODE_MS) {
    dernier = millis();
    if (nbMesures == NB_MESURES) {
      memmove(mesures, mesures + 1, (NB_MESURES - 1) * sizeof(float));
      nbMesures--;
    }
    mesures[nbMesures++] = lire();
    float m = moyenne(mesures, nbMesures);
    if (isnan(m)) {
      String l[] = {"Mesure", "impossible"};
      afficher(l, 2);
    } else if (nbPoints == 0) {
      Serial.print("Mesure : ");
      Serial.print(m, 2);
      Serial.println(" °C");
      String l[] = {"Carte (C)", String(m, 1), "MENU : reference"};
      afficher(l, 3);
    } else {
      Serial.print("Mesure : ");
      Serial.print(m, 2);
      Serial.print(" °C, corrigée : ");
      Serial.print(corriger(m), 2);
      Serial.println(" °C");
      String l[] = {"Carte " + String(m, 1), "Corrige (C)", String(corriger(m), 1),
                    "MENU : point"};
      afficher(l, 4);
    }
  }

  if (boutons.wasPressed(SteamiButton::MENU)) {
    float m = moyenne(mesures, nbMesures);
    if (isnan(m)) {
      return;
    }
    if (nbPoints == 2) {
      nbPoints = 0;
    }
    float depart = roundf(m * 10) / 10;
    float reference = saisirValeur("Thermometre", depart, PAS_C, "C", 1);
    points[nbPoints][0] = m;
    points[nbPoints][1] = reference;
    nbPoints++;
    if (nbPoints == 1) {
      float ecart = m - reference;
      gain = 1.0f;
      decalage = -ecart;
      Serial.print("Mesure ");
      Serial.print(m, 2);
      Serial.print(" °C, référence ");
      Serial.print(reference, 1);
      Serial.print(" °C : écart = ");
      Serial.print(ecart, 2);
      Serial.println(" °C.");
      String l[] = {"Ecart (C)", nombre(ecart, 2)};
      afficher(l, 2);
    } else {
      float g, d;
      if (!deuxPoints(points[0][0], points[0][1], points[1][0], points[1][1], ECART_MIN_C, g,
                      d)) {
        nbPoints = 1;
        Serial.println("Points trop proches : au moins 5 °C d'écart entre les deux mesures.");
        String l[] = {"Points trop", "proches", "5 C au moins"};
        afficher(l, 3);
      } else {
        gain = g;
        decalage = d;
        Serial.print("Deux points : gain=");
        Serial.print(gain, 4);
        Serial.print(" décalage=");
        Serial.print(decalage, 2);
        Serial.println(" °C.");
        String l[] = {"Gain " + String(gain, 4), "Dec. " + nombre(decalage, 2)};
        afficher(l, 2);
      }
    }
    delay(3000);
  }
  delay(50);
}
