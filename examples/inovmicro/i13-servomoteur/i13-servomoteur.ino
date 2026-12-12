// Fiche I-Novmicro : animer avec un servomoteur.
//
// D'après la fiche Animer avec un servomoteur du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM, CC BY-SA 4.0.
// Jumeau du programme MicroPython i13-servomoteur de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i13-servomoteur
//
// Fait aller un servomoteur d'une butée à l'autre, avec une pause d'une seconde à chaque bout,
// sans fin : -90°, puis +90°, puis -90°... Chaque angle s'écrit sur la console série (115200
// bauds). Sans le montage, le croquis tourne sans erreur.
//
// Contrairement à la fiche d'origine, l'angle va de -90° à +90° (la fiche donnait 0° à 180°) et
// l'impulsion va de 0,6 ms à 2,5 ms, soit 1550 + angle * 950 / 90 microsecondes, au lieu de 1 à
// 2 ms : c'est la course du servo des blocs Vittascience de STeaMi. Le servo passe par la
// bibliothèque Servo du cœur STM32 (50 Hz), comme dans le chapitre 7 du kit cyber.
//
// Matériel : un servomoteur (par exemple SG90) dont :
//   fil de signal      sur P10 (sortie PWM à 50 Hz)
//   fil d'alimentation sur une alimentation externe de 5 V (par exemple un boîtier de 4 piles AA)
//   fil de masse       à la masse de l'alimentation, elle-même reliée au GND de la carte
// Le connecteur de la carte ne fournit que du 3,3 V : le servo ne s'alimente pas dessus. La masse
// commune est indispensable, sans elle le servo tremble ou ne bouge pas. Même montage sur toutes
// les révisions.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>
#include <Servo.h>

const uint32_t PAUSE = 1000;  // millisecondes à chaque butée

Servo servo;

// Place le bras du servo à l'angle demandé (-90 à +90 degrés).
void reglerServo(int angle) {
  angle = constrain(angle, -90, 90);
  servo.writeMicroseconds(1550 + angle * 950 / 90);
  Serial.println(angle);
}

void setup() {
  Serial.begin(115200);
  // Impulsions de 600 à 2500 µs. Le dernier argument est la position de départ (-90°) : sans lui, le
  // servo partirait d'abord vers 1500 µs, près du centre.
  servo.attach(P10, 600, 2500, 600);
}

void loop() {
  reglerServo(-90);
  delay(PAUSE);
  reglerServo(90);
  delay(PAUSE);
}
