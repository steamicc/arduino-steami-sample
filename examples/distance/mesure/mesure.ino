// Croquis de la page du wiki « Mesurer la distance (docs/software/arduino/explorer/distance/mesurer.md) ».

#include <SteamiDistance.h>

SteamiDistance distance;

void setup() {
  Serial.begin(115200);
  distance.begin();
}

void loop() {
  Serial.print("Distance : ");
  Serial.print(distance.read());
  Serial.println(" mm");
  delay(500);
}
