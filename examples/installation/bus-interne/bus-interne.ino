// Croquis de la page du wiki « Bibliothèques STeaMi (docs/software/arduino/installation.md) ».

#include <SteamiBoard.h>
#include <SteamiISM330DL.h>

SteamiISM330DL imu(Steami.wire());  // le driver reçoit le bus interne

void setup() {
  Serial.begin(115200);
  if (!imu.begin()) {
    Serial.println("ISM330DL non détecté");
  }
}

void loop() {}
