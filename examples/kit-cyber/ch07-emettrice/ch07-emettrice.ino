// Kit cybersécurité, chapitre 7 : carte émettrice.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 7, CC BY-NC-SA.
// Jumeau du programme MicroPython ch07-emettrice de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch07-emettrice
//
// Carte émettrice : le bouton A envoie par radio le bon mot de passe (`password`), le bouton B
// envoie un texte qui n'est pas le mot de passe (`NIMPORTE QUOI`). La carte coffre-fort ne
// s'ouvre qu'avec le bon, reçu lettre pour lettre. L'écran affiche le titre « Émettrice » et le
// nom radio de la carte, avec les icônes d'activité radio en haut.
//
// Un envoi bloque la carte environ 0,7 s pour un message de 22 octets au plus, puis 0,6 s par
// tranche de 22 octets en plus (mesuré sur V1b et V1c), et jusqu'à 3 s de plus si d'autres cartes
// émettent : le croquis teste « a été appuyé » (le bouton appuyé depuis le dernier test), pas
// « est appuyé ».
//
// Se joue avec la carte coffre-fort de ce chapitre, en Arduino ou en MicroPython.
//
// Matériel : deux cartes STeaMi (coffre-fort et émettrice).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
const char* const BON_MOT_DE_PASSE = "password";
const char* const MAUVAIS_MOT_DE_PASSE = "NIMPORTE QUOI";

SteamiScreen ecran;
SteamiButtons boutons;
SteamiRadio radio;
bool pret = false;

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image de l'écran demande beaucoup de mémoire
  boutons.begin();
  if (!radio.begin()) {
    Serial.print("Pas de radio : ");
    Serial.println(radio.error());
    return;
  }
  radio.setGroup(GROUPE);

  ecran.clear();
  ecran.title("Émettrice");
  ecran.subtitle(radio.name().c_str());
  ecran.show();
  radio.showActivity(ecran);
  pret = true;
}

void loop() {
  if (!pret) {
    return;
  }
  radio.update();
  if (boutons.wasPressed(SteamiButton::A)) {
    radio.send(BON_MOT_DE_PASSE);
  }
  if (boutons.wasPressed(SteamiButton::B)) {
    radio.send(MAUVAIS_MOT_DE_PASSE);
  }
  delay(10);
}
