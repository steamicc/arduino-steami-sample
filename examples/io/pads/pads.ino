// Jumeau Arduino de l'exemple MicroPython io/pads (version en blocs de la page « Entrées et sorties » du wiki, docs/software/blocs/io.md).
// Lit le pad P24 en entrée avec tirage vers le haut et écrit sa valeur chaque seconde : 1 libre, 0 relié à GND.

#include <SteamiPad.h>

SteamiPad padP24(STEAMI_PAD_P24);

void setup() {
  Serial.begin(115200);
  padP24.setInput(true);
}

void loop() {
  Serial.println(padP24.read());
  delay(1000);
}
