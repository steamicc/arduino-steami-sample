// Fiche I-Novmicro : utiliser des boutons-poussoirs.
//
// D'après la fiche Utiliser des boutons-poussoirs du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM, CC BY-SA 4.0.
// Jumeau du programme MicroPython i03-boutons de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i03-boutons
//
// Un duel de réflexes : le premier des boutons A et B appuyé allume sa LED (A : rouge, B : bleue),
// qui reste allumée tant que le bouton est tenu. Pendant ce tour, l'autre bouton est sans effet.
// Un nouveau tour ne commence que quand les deux boutons sont relâchés : les LED s'éteignent alors.
//
// Le croquis teste « est appuyé » (isPressed), pas « a été appuyé » : la LED suit l'état du bouton.
//
// Matériel : les boutons A et B et la LED RVB de la carte, sur toutes les révisions. Aucun montage.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

SteamiButtons boutons;
SteamiLed leds;

// Drapeau : un appui est-il possible pour le tour en cours ?
// Tant qu'il est faux, aucune LED ne réagit avant que les deux boutons soient relâchés.
bool tourLibre = true;

void setup() {
  boutons.begin();
}

void loop() {
  bool aActif = boutons.isPressed(SteamiButton::A);
  bool bActif = boutons.isPressed(SteamiButton::B);

  if (!aActif && !bActif) {
    // Les deux boutons sont relâchés : LED éteintes, le tour suivant s'ouvre.
    leds.off();
    tourLibre = true;
  } else if (tourLibre && aActif) {
    // Premier appui du tour, sur A : LED rouge.
    leds.on(SteamiLed::RED);
    tourLibre = false;
  } else if (tourLibre && bActif) {
    // Premier appui du tour, sur B : LED bleue.
    leds.on(SteamiLed::BLUE);
    tourLibre = false;
  }

  delay(20);
}
