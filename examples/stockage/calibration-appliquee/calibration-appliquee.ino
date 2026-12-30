// Croquis de la page du wiki « Calibrations des capteurs (docs/software/arduino/explorer/fichiers/calibrations.md) ».

#include <SteamiBoard.h>
#include <SteamiTemperature.h>
#include <SteamiAccelerometer.h>
#include <SteamiMagnetometer.h>

SteamiTemperature temperature;
SteamiAccelerometer accelerometre;
SteamiMagnetometer magnetometre;

void afficher(const char* nom, SteamiVector v) {
  Serial.print(nom);
  Serial.print(v.x);
  Serial.print(" ");
  Serial.print(v.y);
  Serial.print(" ");
  Serial.println(v.z);
}

void setup() {
  Serial.begin(115200);
  Steami.begin();  // écrit la release reconnue sur sa propre ligne, avant les mesures

  Serial.print("Température : ");
  Serial.print(temperature.read());
  Serial.println(" °C");
  afficher("Accélération : ", accelerometre.read());
  afficher("Champ magnétique : ", magnetometre.read());
  Steami.printInfo();
}

void loop() {}
