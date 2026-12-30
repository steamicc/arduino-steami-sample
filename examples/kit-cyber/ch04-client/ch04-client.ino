// Kit cybersécurité, chapitre 4 : carte client.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 4, CC BY-NC-SA.
// Jumeau du programme MicroPython ch04-client de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch04-client
//
// Carte client (l'application bancaire). Un appui sur le bouton A envoie la requête
// `demande_solde`, avec l'identifiant du client, aux cartes du groupe 0. Quand la réponse
// `reponse_solde` du serveur arrive, le solde défile sur l'écran ; les autres messages sont
// ignorés. L'écran affiche le titre « Client » et le nom radio de la carte, avec les icônes
// d'activité radio en haut.
//
// Un envoi bloque la carte environ 0,7 s pour un message de 22 octets au plus, puis 0,6 s par
// tranche de 22 octets en plus (mesuré sur V1b et V1c), et jusqu'à 3 s de plus si d'autres cartes
// émettent : le croquis teste « a été appuyé » (le bouton appuyé depuis le dernier test), pas
// « est appuyé ».
//
// Se joue avec la carte serveur de ce chapitre, en Arduino ou en MicroPython : mêmes noms de
// requêtes, même groupe.
//
// Matériel : deux cartes STeaMi (client et serveur). Bibliothèque STeaMi 0.75.0 ou plus
// récente (SteamiScreen::scroll).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
const char* const IDENTIFIANT = "abcdef";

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
  ecran.title("Client");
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
    radio.sendValue("demande_solde", IDENTIFIANT);
  }
  SteamiRadioMessage recu;
  while (radio.receive(recu)) {
    if (recu.name == "reponse_solde") {
      ecran.scroll(recu.value);
    }
  }
  delay(10);
}
