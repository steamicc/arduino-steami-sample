// Kit cybersécurité, chapitre 10 : carte client.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 10, CC BY-NC-SA.
// Jumeau du programme MicroPython ch10-client de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch10-client
//
// Carte client de la calculatrice à distance. Au démarrage, et à chaque appui sur le bouton A, elle
// envoie au serveur la requête `CALCUL` avec l'expression `3*(2+7)`, écrite dans un texte. Quand la
// réponse `RESULTAT` arrive, le résultat défile sur l'écran ; les autres messages sont ignorés.
// L'expression se change dans le croquis (par exemple `5+4`). L'écran affiche le titre « Client »
// et le nom radio de la carte, avec les icônes d'activité radio en haut.
//
// Un envoi bloque la carte environ 0,7 s pour un message de 22 octets au plus, puis 0,6 s par
// tranche de 22 octets en plus (mesuré sur V1b et V1c), et jusqu'à 3 s de plus si d'autres cartes
// émettent : le croquis teste « a été appuyé » (le bouton appuyé depuis le dernier test), pas
// « est appuyé ».
//
// Se joue avec le serveur du chapitre 10 (ou du chapitre 12), en Arduino ou en MicroPython :
// mêmes noms de requêtes, même groupe, même texte.
//
// Matériel : deux cartes STeaMi (client et serveur). Bibliothèque STeaMi 0.75.0 ou plus
// récente (SteamiScreen::scroll).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
const char* const CALCUL = "3*(2+7)";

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

  radio.sendValue("CALCUL", CALCUL);
}

void loop() {
  if (!pret) {
    return;
  }
  radio.update();
  if (boutons.wasPressed(SteamiButton::A)) {
    radio.sendValue("CALCUL", CALCUL);
  }
  SteamiRadioMessage recu;
  while (radio.receive(recu)) {
    if (recu.name == "RESULTAT") {
      ecran.scroll(recu.value);
    }
  }
  delay(10);
}
