// Croquis de la page du wiki « Bus I2C (docs/software/arduino/explorer/broches/i2c/index.md) ».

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
