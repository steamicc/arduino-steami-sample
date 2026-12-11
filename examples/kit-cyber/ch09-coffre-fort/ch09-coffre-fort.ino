// Kit cybersécurité, chapitre 9 : carte coffre-fort.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 9, CC BY-NC-SA.
// Jumeau du programme MicroPython ch09-coffre-fort de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch09-coffre-fort
//
// Carte coffre-fort : un servomoteur sur P10 joue le verrou. Au démarrage, le verrou est fermé
// (servo à -90°) et l'écran affiche « fermé ». La carte ne garde plus le mot de passe mais son
// empreinte (`77323989`, celle de `password`). Chaque chaîne reçue est comparée à cette
// empreinte : si elle est identique, le servo passe à 0° (verrou ouvert) et l'écran affiche
// « ouvert ». Avec le croquis du chapitre 7 sur l'émettrice, qui envoie le mot de passe en
// clair, le coffre reste fermé. Le verrou ne se referme pas seul : appuyer sur RESET pour le
// refermer. Les angles sont ceux du bloc de servo (de -90° à 90°), le livret donne 0° et 90°
// pour la micro:bit. L'écran affiche aussi le titre « Coffre-fort » et le nom radio de la
// carte, avec les icônes d'activité radio en haut.
//
// Câblage du servomoteur : fil rouge sur 3V, fil noir sur GND, fil jaune sur P10.
//
// Le servo passe par la bibliothèque Servo du cœur STM32 (50 Hz), avec la même largeur
// d'impulsion que le programme MicroPython : 0,6 ms à -90° jusqu'à 2,5 ms à 90°, soit 1,55 ms
// à 0°.
//
// Se joue avec la carte émettrice de ce chapitre, en Arduino ou en MicroPython.
//
// Matériel : deux cartes STeaMi (coffre-fort et émettrice) et un servomoteur.

#include <STeaMi.h>
#include <Servo.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
const char* const EMPREINTE = "77323989";
const int FERME = -90;
const int OUVERT = 0;

SteamiScreen ecran;
SteamiRadio radio;
Servo servo;
bool pret = false;

// Largeur de l'impulsion, en µs, pour un angle de -90° à 90° (0,6 ms à 2,5 ms), comme le bloc de servo.
int impulsion(int angle) {
  return 1550 + constrain(angle, -90, 90) * 950 / 90;
}

// Oriente le servo ; le premier appel le branche avec la bonne impulsion.
void tourner(int angle) {
  if (servo.attached()) {
    servo.writeMicroseconds(impulsion(angle));
  } else {
    servo.attach(P10, 600, 2500, impulsion(angle));
  }
}

// Redessine l'écran : le rôle, le nom radio de la carte et l'état du verrou.
void afficher(const char* etat) {
  ecran.clear();
  ecran.title("Coffre-fort");
  ecran.subtitle(radio.name().c_str());
  ecran.text(etat);
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image de l'écran demande beaucoup de mémoire
  if (!radio.begin()) {
    Serial.print("Pas de radio : ");
    Serial.println(radio.error());
    return;
  }
  radio.setGroup(GROUPE);

  tourner(FERME);
  afficher("fermé");
  radio.showActivity(ecran);
  pret = true;
}

void loop() {
  if (!pret) {
    return;
  }
  radio.update();
  SteamiRadioMessage recu;
  while (radio.receive(recu)) {
    // Genre 0 : une chaîne ; les valeurs (genres 1 à 3) ne concernent pas ce programme.
    if (recu.kind == 0 && recu.value == EMPREINTE) {
      tourner(OUVERT);
      afficher("ouvert");
    }
  }
  delay(10);
}
