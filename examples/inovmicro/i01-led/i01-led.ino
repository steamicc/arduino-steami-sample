// Fiche I-Novmicro : faire clignoter une LED.
//
// D'après la fiche Faire clignoter une LED du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM, CC BY-SA 4.0.
// Jumeau du programme MicroPython i01-led de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i01-led
//
// Allume la LED bleue pendant 500 ms, l'éteint pendant 500 ms, et recommence, sans fin.
//
// Matériel : la LED bleue de la carte, sur toutes les révisions. Aucun montage.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

const uint32_t DELAI = 500;  // durée en millisecondes entre chaque changement d'état

SteamiLed led;

void setup() {
}

void loop() {
  led.on(SteamiLed::BLUE);
  delay(DELAI);
  led.off(SteamiLed::BLUE);
  delay(DELAI);
}
