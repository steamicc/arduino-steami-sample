// Activité « Servo : balayage » : un servomoteur de 0° à 180° puis retour.
// Jumeau du programme MicroPython activites/pwm-servo-sweep de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/activites/pwm-servo-sweep
//
// Balaie un servomoteur de 0° à 180° par pas de 10° (une pause de 0,3 s entre deux angles), revient
// à 0°, puis le ramène au centre (90°), où il reste. Chaque angle s'écrit sur la console série
// (115200 bauds). Le balayage se joue une fois ; RESET le relance.
//
// Matériel : les modules Servo et Power du kit Jacdac B de KittenBot et un servomoteur.
//
// Branchement : les deux modules sur le connecteur Jacdac de la carte, le servomoteur sur la
// sortie 1 du module Servo, le chargeur sur le module Power. Le connecteur de la carte ne fournit
// pas assez de courant pour un servomoteur.

#include <STeaMi.h>
#include <SteamiJacdac.h>

const int PAS_DEGRES = 10;
const uint32_t PAUSE_MS = 300;  // entre deux angles

JacdacServo servo(0, 1);  // premier module Servo, sortie 1

// Règle le servo sur un angle et l'écrit sur la console série.
void allerA(int angle) {
  servo.setAngle(angle);
  char ligne[24];
  snprintf(ligne, sizeof ligne, "Angle : %3d°", angle);
  Serial.println(ligne);
  delay(PAUSE_MS);
}

void setup() {
  Serial.begin(115200);
  delay(1000);  // le temps d'ouvrir le moniteur série

  Serial.println("Balayage aller, de 0° à 180°");
  for (int angle = 0; angle <= 180; angle += PAS_DEGRES) {
    allerA(angle);
  }

  Serial.println("Balayage retour, de 180° à 0°");
  for (int angle = 180; angle >= 0; angle -= PAS_DEGRES) {
    allerA(angle);
  }

  Serial.println("Retour au centre");
  allerA(90);
  Serial.println("Balayage terminé");
}

void loop() {
}
