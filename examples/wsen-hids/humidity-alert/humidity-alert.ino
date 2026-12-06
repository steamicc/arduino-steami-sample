// Alarme d'humidité : le buzzer de la carte sonne quand l'humidité de l'air dépasse un seuil de
// risque de moisissure.
//
// Le WSEN-HIDS est sur le bus I2C interne de la STeaMi ; le pilote utilise le bus de la carte,
// Steami.wire(). Il n'est présent que sur V1a/V1b (la V1c a un BME280 à la place).
// Ouvrir le moniteur série à 115200 bauds pour voir les mesures en direct.
// Reprend l'exemple HumidityAlert de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiWsenHids.h>

SteamiWsenHids sensor(Steami.wire());  // le bus I2C interne de la carte

constexpr float HUMIDITY_THRESHOLD = 70.0f;  // %RH : risque de moisissure au-dessus

void buzzAlert() {
  tone(SPEAKER, 1500, 200);
  delay(300);
  tone(SPEAKER, 1500, 200);
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attend jusqu'à 2 s un moniteur connecté : sur le CDC USB de la STeaMi,
    // !Serial reste vrai tant que l'hôte n'a pas énuméré la carte.
  }

  if (!sensor.begin()) {
    Serial.println("WSEN-HIDS non détecté : vérifier le câblage et l'adresse I2C.");
    while (true) {
      delay(1000);
    }
  }

  sensor.setContinuous(WSEN_HIDS_ODR_1_HZ);
  Serial.println("Alerte d'humidité lancée.");
}

void loop() {
  if (!sensor.dataReady()) {
    delay(10);
    return;
  }

  auto reading = sensor.read();

  Serial.print("T = ");
  Serial.print(reading.temperature, 2);
  Serial.print(" C  |  H = ");
  Serial.print(reading.humidity, 1);
  Serial.println(" %");

  if (reading.humidity > HUMIDITY_THRESHOLD) {
    Serial.println("Attention : humidité trop haute (risque de moisissure).");
    buzzAlert();
  }

  // Attend la prochaine mesure à 1 Hz. L'attente de 10 ms ci-dessus ne sert que pour la
  // dernière fraction de seconde avant le prochain drapeau dataReady.
  delay(1000);
}
