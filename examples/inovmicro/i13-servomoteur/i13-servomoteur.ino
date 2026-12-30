// Fiche I-Novmicro : animer avec un servomoteur.
//
// D'après la fiche Animer avec un servomoteur du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM, CC BY-SA 4.0.
// Jumeau du programme MicroPython i13-servomoteur de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i13-servomoteur
//
// Fait aller un servomoteur d'une butée à l'autre, avec une pause d'une seconde à chaque bout,
// sans fin : 0°, puis 180°, puis 0°... Chaque angle s'écrit sur la console série (115200 bauds).
// Sans les modules, le croquis tourne sans erreur.
//
// Matériel : les modules Servo et Power du kit Jacdac B de KittenBot et un servomoteur.
//
// Branchement : les deux modules sur le connecteur Jacdac de la carte, le servomoteur sur la
// sortie 1 du module Servo, le chargeur sur le module Power. Le connecteur de la carte ne fournit
// pas assez de courant pour un servomoteur.

#include <STeaMi.h>
#include <SteamiJacdac.h>

const uint32_t PAUSE = 1000;  // millisecondes à chaque butée

JacdacServo servo(0, 1);  // premier module Servo, sortie 1

// Place le bras du servo à l'angle demandé (0 à 180 degrés).
void reglerServo(int angle) {
  angle = constrain(angle, 0, 180);
  servo.setAngle(angle);
  Serial.println(angle);
}

void setup() {
  Serial.begin(115200);
}

void loop() {
  reglerServo(0);
  delay(PAUSE);
  reglerServo(180);
  delay(PAUSE);
}
