// Croquis de la page du wiki « Afficher la carte détectée (docs/software/arduino/explorer/avance/carte/detectee.md) ».

#include <SteamiBoard.h>

void setup() {
  Serial.begin(115200);
  Steami.begin();      // reconnaît la carte
  Steami.printInfo();  // affiche le résultat sur le moniteur série
}

void loop() {}
