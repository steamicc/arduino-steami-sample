// Croquis de la page du wiki « Reconnaître la carte (docs/software/arduino/carte.md) ».

#include <SteamiBoard.h>

void setup() {
  Serial.begin(115200);
  Steami.begin(SteamiRelease::V1C);  // force la release V1c
  Steami.printInfo();                // affiche la release et les composants
}

void loop() {}
