// Fiches I-Novmicro : premier programme, des LED et des boutons.
//
// Premier programme commun aux fiches Thonny, VS Code et Vittascience du wiki du LAB
// (I-Novmicro #2), CC BY-SA 4.0.
// Jumeau du programme MicroPython premier-programme de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/premier-programme
//
// Le bouton A allume la LED rouge, le bouton B la LED verte, les deux ensemble la LED bleue. Sans
// bouton appuyé, tout est éteint.
//
// Matériel : les boutons A et B et la LED de la carte, sur toutes les révisions. Aucun montage.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

constexpr unsigned long PAUSE_MS = 20;

SteamiLed leds;
SteamiButtons boutons;

void setup() {
  boutons.begin();
}

void loop() {
  bool a = boutons.isPressed(SteamiButton::A);
  bool b = boutons.isPressed(SteamiButton::B);

  leds.off();
  if (a && b) {
    leds.on(SteamiLed::BLUE);
  } else if (a) {
    leds.on(SteamiLed::RED);
  } else if (b) {
    leds.on(SteamiLed::GREEN);
  }

  delay(PAUSE_MS);
}
