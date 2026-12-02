// Croquis de la page du wiki « Reconnaître la carte (docs/software/arduino/carte.md) ».

#include <SteamiBoard.h>

void setup() {
  Serial.begin(115200);
  Steami.begin();      // reconnaît la carte
  Steami.printInfo();  // affiche le résultat sur le moniteur série
}

void loop() {}
