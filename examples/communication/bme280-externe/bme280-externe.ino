// Croquis de la page du wiki « Bus I2C (docs/software/arduino/explorer/broches/i2c/index.md) ».

// Lit un module BME280 STEMMA QT ou Qwiic, branché sur le bus I2C externe
// (I2C3), à l'adresse 0x77. Une mesure par seconde.

#include <Wire.h>
#include <SteamiBME280.h>

SteamiBME280 capteur(Wire, 0x77);  // 0x76 si le module le permet

void setup() {
  Serial.begin(115200);
  Wire.begin();  // Wire est le bus externe I2C3
  if (!capteur.begin()) {
    Serial.println("BME280 externe non détecté à l'adresse 0x77");
  }
}

void loop() {
  SteamiBME280::ReadResult mesure = capteur.readOneShot();
  Serial.print(mesure.temperature, 1);
  Serial.print(" °C  ");
  Serial.print(mesure.pressure, 1);
  Serial.print(" hPa  ");
  Serial.print(mesure.humidity, 0);
  Serial.println(" %");
  delay(1000);
}
