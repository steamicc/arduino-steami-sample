// Baguette magique Jacdac. Le module Accelerometer, au bout d'une baguette,
// commande une bande de LED. Le tenir à plat, composants vers le haut et texte
// lisible, puis faire un geste :
//
// - pencher à gauche : une comète bleue file vers le début de la bande ;
// - pencher à droite : une comète verte file vers la fin ;
// - baisser le bord du bas (celui du côté du corps) : un soleil se lève au
//   milieu ;
// - secouer : des étincelles ;
// - baisser le bord du haut : tout s'éteint.
//
// Matériel : les modules Accelerometer et RGB Strip du kit Jacdac B de
// KittenBot, une bande de LED et une baguette. Régler LONGUEUR sur le nombre de
// LED de la bande.
//
// Alimentation : brancher aussi le module Power du kit B, avec son chargeur.
// Le connecteur de la carte ne fournit pas assez de courant pour une bande de LED.
//
// Pas encore essayé avec les vrais modules.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;

const int LONGUEUR = 30;  // LED de la bande, 75 au plus
const int QUEUE = 8;      // LED de la queue des comètes
const int PAS = 2;        // LED parcourues par une comète à chaque image
const unsigned long PERIODE_MS = 100;  // dix images par seconde

JacdacAccelerometer baguette;
JacdacRgbStrip bande(0, LONGUEUR);

const int RIEN = 0;
const int COMETE_BLEUE = 1;
const int COMETE_VERTE = 2;
const int SOLEIL = 3;
const int ETINCELLES = 4;
const char* const NOMS[5] = {"Éteint", "Comète bleue", "Comète verte", "Soleil",
                             "Étincelles"};

// Secouer penche aussi le module : chercher la secousse en premier.
const int NB_GESTES = 5;
const JacdacGesture GESTES[NB_GESTES] = {
    JacdacGesture::SHAKE, JacdacGesture::TILT_LEFT, JacdacGesture::TILT_RIGHT,
    JacdacGesture::TILT_UP, JacdacGesture::TILT_DOWN};
const int EFFETS[NB_GESTES] = {ETINCELLES, COMETE_BLEUE, COMETE_VERTE, SOLEIL,
                               RIEN};

int eclats[LONGUEUR];  // la lumière de chaque étincelle
int effet = RIEN;
int etape = 0;  // images depuis le début de l'effet
unsigned long prochain;  // l'heure de la prochaine image

void afficher() {
  ecran.clear();
  ecran.title("BAGUETTE");
  ecran.text(NOMS[effet]);
  ecran.subtitle("Pencher", "ou secouer", STEAMI_LIGHT);
  ecran.show();
}

// L'effet du geste fait depuis la dernière lecture, sinon l'effet en cours
int lireGeste() {
  int choisi = effet;
  bool trouve = false;
  for (int i = 0; i < NB_GESTES; i++) {
    // Lire tous les gestes, pour oublier ceux qui accompagnent le premier.
    if (baguette.wasGesture(GESTES[i]) && !trouve) {
      trouve = true;
      choisi = EFFETS[i];
    }
  }
  return choisi;
}

// Une tête brillante et une queue de plus en plus sombre derrière elle
void comete(int tete, int sens, bool bleue) {
  for (int i = 0; i < LONGUEUR; i++) {
    int distance = ((tete - i) * sens + LONGUEUR) % LONGUEUR;
    int lumiere = distance < QUEUE ? 255 * (QUEUE - distance) / QUEUE : 0;
    if (bleue) {
      bande.setPixel(i, 0, 0, lumiere);
    } else {
      bande.setPixel(i, 0, lumiere, 0);
    }
  }
  bande.show();
}

// Le soleil grandit depuis le milieu de la bande.
void soleil(int rayon) {
  for (int i = 0; i < LONGUEUR; i++) {
    if (abs(i - LONGUEUR / 2) <= rayon) {
      bande.setPixel(i, 255, 120, 0);
    } else {
      bande.setPixel(i, 0, 0, 0);
    }
  }
  bande.show();
}

// Chaque étincelle s'éteint peu à peu ; une nouvelle s'allume au hasard.
void etincelles() {
  for (int i = 0; i < LONGUEUR; i++) {
    eclats[i] = eclats[i] * 4 / 5;
  }
  eclats[random(LONGUEUR)] = 255;
  for (int i = 0; i < LONGUEUR; i++) {
    bande.setPixel(i, eclats[i], eclats[i], eclats[i]);
  }
  bande.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  bande.clear();
  afficher();
  prochain = millis();
}

// Une image de l'effet
void loop() {
  int nouveau = lireGeste();
  if (nouveau != effet) {
    effet = nouveau;
    randomSeed(micros());  // le moment du geste : jamais les mêmes étincelles
    etape = 0;
    tone(SPEAKER, 440 + 110 * effet, 80);
    if (effet == RIEN) {
      bande.clear();
    }
    afficher();
  }
  if (effet == COMETE_BLEUE) {
    comete(LONGUEUR - 1 - etape * PAS % LONGUEUR, -1, true);
  } else if (effet == COMETE_VERTE) {
    comete(etape * PAS % LONGUEUR, 1, false);
  } else if (effet == SOLEIL) {
    soleil(min(etape, LONGUEUR));
  } else if (effet == ETINCELLES) {
    etincelles();
  }
  etape++;
  // Un horaire fixe : un tour trop long est rattrapé par les suivants.
  prochain += PERIODE_MS;
  long attente = (long)(prochain - millis());
  if (attente > 0) {
    delay(attente);
  } else if (attente < -(long)PERIODE_MS) {  // trop de retard
    prochain = millis();
  }
}
