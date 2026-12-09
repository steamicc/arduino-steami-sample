// Jumeau Arduino de l'exemple MicroPython io/led (version en blocs de la page « Entrées et sorties » du wiki, docs/software/blocs/io.md).
// Fait clignoter la LED bleue : 500 ms allumée, 500 ms éteinte.

#include <SteamiLed.h>

SteamiLed led;

void setup() {}

void loop() {
  led.on(SteamiLed::BLUE);
  delay(500);
  led.off(SteamiLed::BLUE);
  delay(500);
}
