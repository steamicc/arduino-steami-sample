// 1, 2, 3, soleil Jacdac : le jeu de la cour de récréation, avec une molette.
// Quand l'anneau de LED est vert, tourner le bouton rotatif fait avancer :
// chaque cran compte, dans un sens comme dans l'autre, et la jauge de l'écran
// se remplit. L'anneau passe à l'orange, puis au rouge : il faut alors lâcher
// la molette. Un seul cran au rouge renvoie au départ. Arriver au bout de la
// jauge (60 crans, trois tours) gagne. Les durées du vert et du rouge changent
// à chaque fois. Un appui sur la molette relance une partie.
//
// Matériel : les modules Rotary Button et RGB Ring du kit Jacdac A de
// KittenBot, branchés sur le connecteur Jacdac de la carte.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacRotaryButton molette;
JacdacRgbRing anneau;

const int ARRIVEE = 60;  // crans pour gagner
const int NOTES[4] = {523, 659, 784, 1047};  // do, mi, sol, do

int avance = 0;      // crans parcourus
float position = 0;  // dernière position lue de la molette, NAN sans réponse

void demander(const char* nom) {
  ecran.clear();
  ecran.title("SOLEIL");
  ecran.subtitle("Brancher :", nom, STEAMI_WHITE);
  ecran.show();
}

// Attend la molette si elle est débranchée ; rend true s'il a fallu attendre.
bool attendreMolette() {
  if (molette.isConnected()) {
    return false;
  }
  demander("Bouton rotatif");
  while (!molette.isConnected()) {
    delay(200);
  }
  return true;
}

// La même chose pour l'anneau
bool attendreAnneau() {
  if (anneau.isConnected()) {
    return false;
  }
  demander("Anneau de LED");
  while (!anneau.isConnected()) {
    delay(200);
  }
  return true;
}

void afficher(const char* feu, SteamiRgb couleur) {
  ecran.clear();
  ecran.gauge(avance, 0, ARRIVEE, couleur);
  ecran.text(feu, SteamiAt::CENTER, STEAMI_WHITE, ecran.width() > 128 ? 2 : 1);
  ecran.show();
}

// Les crans tournés depuis la dernière lecture, 0 si la molette est absente
int cransTournes() {
  float avant = position;
  position = molette.position();
  if (isnan(position) || isnan(avant)) {
    return 0;
  }
  return abs((int)position - (int)avant);
}

// Vert : chaque cran fait avancer.
void feuVert() {
  anneau.fill(0, 255, 0);
  afficher("VERT", STEAMI_GREEN);
  unsigned long debut = millis();
  unsigned long duree = random(1500, 4001);
  while (millis() - debut < duree && avance < ARRIVEE) {
    int crans = cransTournes();
    if (crans > 0) {
      avance = min(ARRIVEE, avance + crans);
      afficher("VERT", STEAMI_GREEN);
    }
    delay(30);
  }
}

// Orange : le temps de lâcher la molette.
void feuOrange() {
  anneau.fill(255, 100, 0);
  delay(600);
  position = molette.position();
}

// Rouge : un seul cran renvoie au départ.
void feuRouge() {
  anneau.fill(255, 0, 0);
  afficher("ROUGE", STEAMI_RED);
  unsigned long debut = millis();
  unsigned long duree = random(1500, 3501);
  while (millis() - debut < duree) {
    if (cransTournes() > 0) {
      avance = 0;
      tone(SPEAKER, 150, 500);
      afficher("BOUGÉ !", STEAMI_RED);
      delay(1500);
      position = molette.position();  // oublier les crans de la pause
      return;
    }
    delay(30);
  }
}

void afficherGagne() {
  ecran.clear();
  ecran.face(SteamiFace::HAPPY, STEAMI_GREEN);
  ecran.subtitle("GAGNÉ !", STEAMI_GREEN);
  ecran.show();
}

void feter() {
  afficherGagne();
  for (int i = 0; i < 4; i++) {
    tone(SPEAKER, NOTES[i], 150);
    delay(160);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  attendreMolette();
  attendreAnneau();
}

// Une partie
void loop() {
  avance = 0;
  position = molette.position();
  randomSeed(micros());  // le moment dépend de la molette, puis de l'appui
  while (avance < ARRIVEE) {
    if (attendreMolette()) {
      position = molette.position();
    }
    feuVert();
    if (avance < ARRIVEE) {
      feuOrange();
      feuRouge();
    }
  }
  feter();
  molette.wasPressed();  // oublier un appui fait pendant la partie
  while (!molette.wasPressed()) {
    if (attendreMolette()) {
      afficherGagne();
    }
    delay(50);
  }
}
