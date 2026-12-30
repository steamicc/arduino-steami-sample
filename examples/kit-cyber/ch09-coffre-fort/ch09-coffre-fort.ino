// Kit cybersécurité, chapitre 9 : carte coffre-fort.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 9, CC BY-NC-SA.
// Jumeau du programme MicroPython ch09-coffre-fort de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch09-coffre-fort
//
// Carte coffre-fort : un servomoteur, sur la sortie 1 du module Jacdac Servo, joue le verrou.
// Au démarrage, le verrou est fermé (servo à 0°) et l'écran affiche « fermé ». La carte ne
// garde plus le mot de passe mais son empreinte (`77323989`, celle de `password`). Chaque
// chaîne reçue est comparée à cette empreinte : si elle est identique, le servo passe à 90°
// (verrou ouvert) et l'écran affiche « ouvert ». Avec le croquis du chapitre 7 sur l'émettrice,
// qui envoie le mot de passe en clair, le coffre reste fermé. Le verrou ne se referme pas
// seul : appuyer sur RESET pour le refermer. Les angles sont ceux du livret : 0° et 90°.
// L'écran affiche aussi le titre « Coffre-fort » et le nom radio de la carte, avec les icônes
// d'activité radio en haut.
//
// Se joue avec la carte émettrice de ce chapitre, en Arduino ou en MicroPython.
//
// Matériel : deux cartes STeaMi (coffre-fort et émettrice), les modules Servo et Power du kit
// Jacdac B de KittenBot et un servomoteur.
//
// Branchement : les deux modules sur le connecteur Jacdac de la carte, le servomoteur sur la
// sortie 1 du module Servo, le chargeur sur le module Power. Le connecteur de la carte ne fournit
// pas assez de courant pour un servomoteur.

#include <STeaMi.h>
#include <SteamiJacdac.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
const char* const EMPREINTE = "77323989";
const int FERME = 0;  // angles du verrou, en degrés
const int OUVERT = 90;

SteamiScreen ecran;
SteamiRadio radio;
JacdacServo servo(0, 1);  // premier module Servo, sortie 1
bool pret = false;

// Efface l'écran sauf la bande du haut (un dixième de la hauteur), où la radio dessine ses icônes :
// ecran.clear() effacerait aussi l'icône de réception.
void effacerSousIcones() {
  int bande = ecran.height() / 10;
  ecran.rect(0, bande, ecran.width(), ecran.height() - bande, STEAMI_BLACK, true);
}

// Redessine l'écran : le rôle, le nom radio de la carte et l'état du verrou.
void afficher(const char* etat) {
  effacerSousIcones();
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

  servo.setAngle(FERME);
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
      servo.setAngle(OUVERT);
      afficher("ouvert");
    }
  }
  delay(10);
}
