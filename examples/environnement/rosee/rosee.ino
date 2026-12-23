// Écrit sur la console série, toutes les 2 secondes, le point de rosée en °C.

#include <SteamiHumidity.h>

SteamiHumidity humidite;

void setup() {
  Serial.begin(115200);
  humidite.begin();
}

void loop() {
  Serial.println(humidite.dewPoint());
  delay(2000);
}
