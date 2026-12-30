// Kit cybersécurité, chapitre 11 : carte malveillante.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 11, CC BY-NC-SA.
// Jumeau du programme MicroPython ch11-malveillante de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch11-malveillante
//
// Carte malveillante : le client du chapitre 10, avec un calcul modifié. Au démarrage, et à chaque
// appui sur le bouton A, elle envoie au serveur la requête `CALCUL` avec un texte en trois lignes :
// le calcul `1+1`, puis les instructions `steami_screen.face('skull')` et `steami_screen.show()`.
// Le serveur du chapitre 10 exécute tout le texte : il répond 2, mais dessine aussi une tête de
// mort sur son écran. Quand la réponse `RESULTAT` arrive, le résultat défile sur l'écran. L'écran
// affiche le titre « Malveillante » et le nom radio de la carte, avec les icônes d'activité radio
// en haut.
//
// Un autre texte injecté donne une autre action : une instruction par ligne, comme en Python
// (le serveur Arduino reconnaît `face`, `show` et `clear`, voir calculatrice.h).
//
// Un envoi bloque la carte environ 0,7 s pour un message de 22 octets au plus, puis 0,6 s par
// tranche de 22 octets en plus (mesuré sur V1b et V1c), et jusqu'à 3 s de plus si d'autres cartes
// émettent : le croquis teste « a été appuyé » (le bouton appuyé depuis le dernier test), pas
// « est appuyé ».
//
// Se joue avec le serveur du chapitre 10 (et du chapitre 12, qui refuse l'injection), en Arduino
// ou en MicroPython : mêmes noms de requêtes, même groupe, même texte.
//
// Matériel : deux cartes STeaMi (serveur du chapitre 10 et malveillante). Bibliothèque STeaMi
// 0.75.0 ou plus récente (SteamiScreen::scroll).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
// Le calcul, un saut de ligne, puis deux instructions qui dessinent la tête de mort.
const char* const CALCUL = "1+1\nsteami_screen.face('skull')\nsteami_screen.show()";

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
  ecran.title("Malveillante");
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
