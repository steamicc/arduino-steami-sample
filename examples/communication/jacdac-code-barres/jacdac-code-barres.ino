// Lecteur de code à barres Jacdac : la bille du capteur de ligne roule sur une
// feuille où un nombre de 0 à 15 est dessiné en barres noires. La carte lit les
// barres, affiche le nombre, le montre en binaire sur 4 LED de l'anneau et fait
// deux bips aigus. Si la parité est fausse ou s'il manque des barres, elle
// affiche « Relire », l'anneau devient rouge et elle fait un bip grave.
//
// Le code : des barres noires parallèles, larges comme la feuille, séparées par
// des blancs de 1 cm. Une barre étroite (1 cm) vaut 0, une barre large (3 cm)
// vaut 1. Sept barres en tout : une barre étroite de départ, 4 barres de données
// (le bit de poids fort d'abord), une barre de parité (parmi ces 5 barres, le
// nombre de barres larges est pair) et une barre large de fin. Le nombre 5
// (0101 en binaire), à traverser de gauche à droite, chaque signe valant un
// demi-centimètre :
//
//     ->  ##  ##  ######  ##  ######  ##  ######
//         D   0   1       0   1       P   F
//         départ, puis les bits 0 1 0 1, puis la parité 0, puis la fin
//
// À l'envers, le code commence par une barre large : la carte affiche
// « Relire ».
//
// Poser la bille sur le blanc avant la première barre et attendre le petit bip :
// la carte est prête. Elle le fait de nouveau après chaque lecture, quand la
// bille est restée 1 seconde sur le blanc. Rouler alors perpendiculairement aux
// barres, lentement : environ 1 seconde pour 3 cm. Le
// croquis lit le capteur une vingtaine de fois par seconde au plus, et le rythme
// du vrai module n'est pas connu. La vitesse peut changer un peu en route :
// chaque barre est comparée aux blancs voisins. Après la dernière barre, rester
// sur le blanc. Une lecture est abandonnée si la bille reste plus de 2 secondes
// sur un blanc avant la septième barre.
//
// Matériel : les modules Line Sensor et LED Lights du Climate Action Kit de
// Forward Education, branchés sur le connecteur Jacdac de la carte, l'écran et
// le buzzer. Alimentation : le connecteur de la carte ; la bibliothèque limite
// le courant des LED. Sans le capteur, l'écran le dit.
//
// Bibliothèque : STeaMi (SteamiScreen et SteamiJacdac).
//
// Pas encore essayé avec les vrais modules.
#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacLineSensor capteur;
JacdacRgbRing anneau;

const float SOMBRE = 40;  // % de lumière : en dessous, la bille est sur une barre
const float CLAIR = 60;  // au-dessus : sur un blanc ; entre les deux, rien ne change
const unsigned long LARGE = 2;  // une barre est large au-delà de 2 fois les blancs voisins
const int BARRES = 7;  // départ, 4 bits, parité, fin
const unsigned long ABANDON = 2000;  // ms sur un blanc avant d'abandonner une lecture
const unsigned long CALME = 1000;  // ms sur le blanc avant une lecture : la bille est posée
const int PAUSE = 50;  // ms entre deux mesures
const unsigned long RAPPEL = 2000;  // ms : l'image de l'anneau est renvoyée, s'il a redémarré

// Ce que montrent l'écran et l'anneau, en dehors d'un nombre de 0 à 15
const int PRET = -1;
const int RELIRE = -2;
const int ABSENT = -3;
const int AUCUN = -4;  // rien encore

int affiche = AUCUN;  // ce que montre l'écran
int eclaire = AUCUN;  // ce que montre l'anneau
unsigned long envoi = 0;  // dernière image envoyée à l'anneau
unsigned long barres[BARRES];
unsigned long blancs[BARRES - 1];
int nbBarres = 0;
int nbBlancs = 0;
bool pret = false;  // la bille est posée sur le blanc : la prochaine barre sera la première
bool enBlanc = false;  // sur le blanc, en attendant d'être prêt
unsigned long calme = 0;  // depuis quand
bool sombre = false;
unsigned long depuis = 0;  // dernier passage entre noir et blanc

// Vrai si la bille est sur du noir ; sombre dit si elle y était déjà.
bool estSombre(bool sombre, float clarte) {
  if (sombre) {
    return !(clarte > CLAIR);
  }
  return clarte < SOMBRE;
}

// Le nombre lu, ou RELIRE. Les durées des 7 barres et des 6 blancs qui les séparent.
int decoder(const unsigned long barres[], int n, const unsigned long blancs[]) {
  if (n != BARRES) {
    return RELIRE;
  }
  int nombre = 0;
  int larges = 0;
  for (int i = 0; i < BARRES; i++) {
    // les blancs voisins : un seul aux deux extrémités
    int avant = i > 0 ? i - 1 : 0;
    int apres = i < BARRES - 1 ? i : BARRES - 2;
    unsigned long somme = blancs[avant];
    unsigned long voisins = 1;
    if (apres != avant) {
      somme += blancs[apres];
      voisins = 2;
    }
    bool large = barres[i] * voisins > LARGE * somme;
    if ((i == 0 && large) || (i == BARRES - 1 && !large)) {  // à l'envers, ou pas en entier
      return RELIRE;
    }
    if (i >= 1 && i <= 5) {  // les données et leur parité
      larges += large;
    }
    if (i >= 1 && i <= 4) {
      nombre = nombre * 2 + large;
    }
  }
  return larges % 2 ? RELIRE : nombre;  // parité
}

void afficher(int etat) {
  ecran.clear();
  ecran.title("CODE BARRES");
  if (etat == ABSENT) {
    ecran.subtitle("Module absent", STEAMI_LIGHT);
  } else if (etat == PRET) {
    ecran.subtitle("Rouler", "lentement", STEAMI_LIGHT);
  } else if (etat == RELIRE) {
    ecran.value("Relire", nullptr, STEAMI_RED);
  } else {
    ecran.value(etat, nullptr, SteamiAt::CENTER, "Nombre", STEAMI_GREEN);
    char bits[5];
    for (int i = 0; i < 4; i++) {
      bits[i] = (etat >> (3 - i)) & 1 ? '1' : '0';
    }
    bits[4] = '\0';
    ecran.subtitle(bits, STEAMI_LIGHT);
  }
  ecran.show();
}

// Tout rouge pour Relire ; un nombre en binaire sur les 4 premières LED.
void eclairer() {
  int n = anneau.numPixels();  // 0 sans l'anneau
  int image = affiche == ABSENT ? PRET : affiche;  // éteint dans les deux cas
  if (n == 0) {
    eclaire = AUCUN;  // à rallumer au retour de l'anneau
  } else if (image != eclaire || (nbBarres == 0 && millis() - envoi > RAPPEL)) {
    eclaire = image;
    envoi = millis();
    for (int i = 0; i < n; i++) {
      if (image == RELIRE) {
        anneau.setPixel(i, 255, 0, 0);
      } else if (image >= 0 && i < 4) {  // vert : 1, bleu faible : 0
        bool bit = (image >> (3 - i)) & 1;
        anneau.setPixel(i, 0, bit ? 255 : 0, bit ? 0 : 60);
      } else {
        anneau.setPixel(i, 0, 0, 0);
      }
    }
    anneau.show();
  }
}

// Met à jour l'écran et l'anneau, seulement si leur contenu change.
void montrer(int etat) {
  if (etat != affiche) {
    affiche = etat;
    afficher(etat);
    eclairer();
  }
}

// Le résultat d'une lecture : un nombre, ou RELIRE.
void annoncer(int nombre) {
  montrer(nombre);
  if (nombre == RELIRE) {
    tone(SPEAKER, 200, 500);
  } else {
    tone(SPEAKER, 1760, 100);
    delay(180);
    tone(SPEAKER, 1760, 100);
  }
}

void oublier() {
  nbBarres = 0;
  nbBlancs = 0;
}

void setup() {
  Serial.begin(115200);  // un module absent y est signalé (J01)
  ecran.begin();
}

void loop() {
  float clarte = capteur.read().spot2;  // le point du milieu
  unsigned long maintenant = millis();
  if (isnan(clarte)) {  // le module est débranché
    montrer(ABSENT);
    oublier();
    pret = false;
    enBlanc = false;
  } else {
    if (affiche == AUCUN || affiche == ABSENT) {
      montrer(PRET);
    }
    if (!pret) {
      if (!(clarte > CLAIR)) {
        enBlanc = false;
      } else if (!enBlanc) {
        enBlanc = true;
        calme = maintenant;
      } else if (maintenant - calme >= CALME) {
        pret = true;
        sombre = false;
        enBlanc = false;
        tone(SPEAKER, 880, 40);
      }
    } else if (estSombre(sombre, clarte) != sombre) {
      unsigned long duree = maintenant - depuis;
      depuis = maintenant;
      if (sombre) {  // fin d'une barre
        barres[nbBarres++] = duree;
      } else if (nbBarres > 0) {  // fin d'un blanc entre deux barres
        blancs[nbBlancs++] = duree;
      }
      sombre = !sombre;
      if (nbBarres == BARRES) {
        annoncer(decoder(barres, nbBarres, blancs));
        oublier();
        pret = false;
      }
    } else if (nbBarres > 0 && !sombre && maintenant - depuis > ABANDON) {
      annoncer(RELIRE);  // il manque des barres
      oublier();
      pret = false;
    } else if (sombre && maintenant - depuis > 2 * ABANDON) {
      oublier();  // le capteur est soulevé, ou posé sur du noir
      pret = false;
    }
  }
  eclairer();  // anneau branché ou rebranché
  delay(PAUSE);
}
