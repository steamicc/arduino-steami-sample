// Minuterie d'escalier Jacdac. La lumière qui s'éteint toute seule, comme dans
// une cage d'escalier. Un appui sur le bouton carré allume la lampe ; le
// curseur règle la durée, de 5 à 60 secondes, et les LED jaunes de l'anneau
// montrent le temps qui reste. Un nouvel appui repart pour toute la durée. S'il
// fait déjà jour, le capteur de lumière le voit et la lampe reste éteinte :
// c'est de l'énergie économisée.
//
// Matériel : les modules Keycap Button, Slider, Light Sensor et RGB Ring du kit
// Jacdac A de KittenBot, le module Relay du kit B, et une petite lampe avec sa
// pile. Placer le capteur de lumière loin de la lampe.
//
// Danger : le relais accepte 5 V et 1 A au plus. Ne jamais y brancher une lampe
// du secteur, ni rien qui se branche sur une prise.
//
// Alimentation : brancher aussi le module Power du kit B, avec son chargeur.
// Le connecteur de la carte ne fournit pas assez de courant pour le relais.
//
// Pas encore essayé avec les vrais modules.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacKeycapButton bouton;
JacdacSlider curseur;
JacdacLightSensor capteur;
JacdacRelay lampe;
JacdacRgbRing anneau;

const int N = 8;  // LED de l'anneau du kit A
const int DUREE_MIN = 5;  // secondes, curseur en bas
const int DUREE_MAX = 60;  // secondes, curseur en haut
const int JOUR = 50;  // %, au-dessus il fait jour

int duree = 20;
int montree = -1;  // la durée que l'écran montre

// La durée choisie, en secondes ; sans curseur, elle ne change pas.
int lireDuree() {
  float position = curseur.position();
  if (isnan(position)) {
    return duree;
  }
  return DUREE_MIN + (int)(position * (DUREE_MAX - DUREE_MIN) / 100);
}

void afficher(const char* message, SteamiRgb couleur, const char* conseil) {
  ecran.clear();
  ecran.title("MINUTERIE");
  ecran.text(message, SteamiAt::CENTER, couleur, 2);
  ecran.subtitle(conseil, STEAMI_LIGHT);
  ecran.show();
}

void afficherSecondes(int secondes, SteamiRgb couleur, const char* conseil) {
  char message[12];
  snprintf(message, sizeof(message), "%d s", secondes);
  afficher(message, couleur, conseil);
}

// Une LED par huitième du temps qui reste
void montrer(long resteMs) {
  int allumees = (resteMs * N + duree * 1000L - 1) / (duree * 1000L);
  for (int i = 0; i < N; i++) {
    if (i < allumees) {
      anneau.setPixel(i, 255, 160, 0);
    } else {
      anneau.setPixel(i, 0, 0, 0);
    }
  }
  anneau.show();
}

// Allume la lampe pendant la durée choisie ; un appui repart de zéro.
void eclairer() {
  unsigned long debut = millis();
  int montre = -1;  // les secondes que l'écran montre
  while (true) {
    if (bouton.wasPressed()) {
      tone(SPEAKER, 880, 60);
      duree = lireDuree();
      debut = millis();
    }
    long resteMs = duree * 1000L - (long)(millis() - debut);
    if (resteMs <= 0) {
      break;
    }
    // Un relais qui redémarre s'ouvre : le refermer.
    if (!lampe.isOn()) {
      lampe.on();
    }
    montrer(resteMs);
    int secondes = (resteMs + 999) / 1000;
    if (secondes != montre) {
      montre = secondes;
      afficherSecondes(secondes, STEAMI_YELLOW, "Appuyer : encore");
    }
    delay(100);
  }
  lampe.off();
  anneau.clear();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  lampe.off();
  anneau.clear();
}

void loop() {
  duree = lireDuree();
  if (duree != montree) {
    montree = duree;
    afficherSecondes(duree, STEAMI_WHITE, "Appuyer : allumer");
  }
  if (bouton.wasPressed()) {
    montree = -1;
    if (capteur.lightLevel() > JOUR) {  // faux pour NAN : allumer
      tone(SPEAKER, 300, 200);
      afficher("JOUR", STEAMI_WHITE, "Lampe inutile");
      delay(1500);
    } else {
      tone(SPEAKER, 880, 60);
      eclairer();
    }
  }
  delay(100);
}
