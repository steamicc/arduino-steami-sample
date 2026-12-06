// Station météo : surveillance continue à faible bruit en mode normal.
//
// Le capteur est réglé comme Bosch le recommande pour la météo : suréchantillonnage x1 sur chaque
// voie et filtre IIR coupé. En mode normal, la puce mesure toute seule (ici une fois par seconde,
// puis elle dort) : read() rend donc tout de suite les dernières valeurs, sans rien déclencher.
// La tendance de la pression (en hausse, en baisse) compare chaque rapport au précédent.
//
// Le BME280 de la STeaMi V1c est sur le bus I2C interne de la carte (Steami.wire()). Téléverser
// puis ouvrir le moniteur série à 115200 bauds. Changer REPORT_PERIOD_MS pour rapporter plus ou
// moins souvent.
// Reprend l'exemple WeatherStation de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBME280.h>
#include <SteamiBoard.h>

constexpr uint32_t REPORT_PERIOD_MS = 10000;

SteamiBME280 sensor(Steami.wire());  // le bus I2C interne de la carte

float lastPressure = NAN;

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attend jusqu'à 2 s un moniteur connecté.
  }

  if (!sensor.begin()) {
    Serial.println("BME280 non détecté : vérifier qu'il s'agit d'une carte STeaMi V1c.");
    while (true) {
      delay(1000);
    }
  }

  sensor.setOversampling(BME280_OSRS_X1, BME280_OSRS_X1, BME280_OSRS_X1);
  sensor.setIirFilter(BME280_FILTER_OFF);
  sensor.setContinuous(BME280_STANDBY_1000_MS);
  // Laisse finir la première conversion : les registres de données sont vides avant.
  delay(sensor.measurementTimeMs() + 10);
  Serial.println("Station météo lancée.");
}

void loop() {
  auto reading = sensor.read();
  if (isnan(reading.temperature)) {
    Serial.println("Lecture du BME280 impossible.");
    delay(REPORT_PERIOD_MS);
    return;
  }

  Serial.print("T = ");
  Serial.print(reading.temperature, 1);
  Serial.print(" C  |  H = ");
  Serial.print(reading.humidity, 0);
  Serial.print(" %  |  P = ");
  Serial.print(reading.pressure, 1);
  Serial.print(" hPa  |  tendance : ");
  if (isnan(lastPressure)) {
    Serial.println("n/a");
  } else if (reading.pressure > lastPressure + 0.1f) {
    Serial.println("en hausse");
  } else if (reading.pressure < lastPressure - 0.1f) {
    Serial.println("en baisse");
  } else {
    Serial.println("stable");
  }
  lastPressure = reading.pressure;

  delay(REPORT_PERIOD_MS);
}
