// Kit cybersécurité, chapitre 3 : premier programme.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 3, CC BY-NC-SA.
// Jumeau du programme MicroPython ch03-premier-programme de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch03-premier-programme
//
// Le même programme se téléverse sur toutes les cartes : le bouton A envoie la chaîne
// « Bonjour ! » par radio aux autres cartes du groupe 0, et chaque chaîne reçue défile sur
// l'écran. L'écran affiche le titre « Premier programme » et le nom radio de la carte, avec
// les icônes d'activité radio en haut (envoi et réception). Le groupe 0 est celui de toutes les
// corrections du kit : pour que plusieurs équipes ne s'entendent pas, changer GROUPE (0 à 255)
// sur les cartes de chaque équipe.
//
// Un envoi bloque la carte environ 0,7 s pour un message de 22 octets au plus, puis 0,6 s par
// tranche de 22 octets en plus (mesuré sur V1b et V1c), et jusqu'à 3 s de plus si d'autres cartes
// émettent : le croquis teste « a été appuyé » (le bouton appuyé depuis le dernier test), pas
// « est appuyé ».
//
// Une carte avec ce croquis et une carte avec le programme MicroPython se parlent : mêmes
// messages, même groupe.
//
// Matériel : une carte STeaMi (3 cartes pour voir l'échange). Bibliothèque STeaMi 0.75.0 ou
// plus récente (SteamiScreen::scroll).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
const char* const MESSAGE = "Bonjour !";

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
  ecran.title("Premier programme");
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
    radio.send(MESSAGE);
  }
  SteamiRadioMessage recu;
  while (radio.receive(recu)) {
    // Genre 0 : une chaîne ; les valeurs (genres 1 à 3) ne concernent pas ce programme.
    if (recu.kind == 0) {
      ecran.scroll(recu.value);
    }
  }
  delay(10);
}
