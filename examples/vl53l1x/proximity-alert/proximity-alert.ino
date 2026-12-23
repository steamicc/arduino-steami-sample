// Télémètre : l'alarme de proximité.
//
// Le buzzer sonne tant qu'un objet est à moins de 200 mm du capteur
// (ALARM_THRESHOLD_MM), et sa note monte quand l'objet s'approche : 500 Hz à
// 200 mm, 1500 Hz tout près. Le moniteur série (115200 bauds) écrit chaque mesure.
//
// Le télémètre VL53L1X est sur le bus I2C interne de la carte (Steami.wire()),
// sur toutes les révisions. Aucun branchement externe.
// Reprend l'exemple ProximityAlarm de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiVL53L1X.h>

#ifndef SPEAKER
#define SPEAKER LED_BUILTIN
#endif

constexpr uint16_t ALARM_THRESHOLD_MM = 200;

SteamiVL53L1X sensor(Steami.wire());  // le bus I2C interne de la carte

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attendre jusqu'à 2 s le port série USB pour ne pas perdre les messages ci-dessous.
  }

  pinMode(SPEAKER, OUTPUT);
  noTone(SPEAKER);

  if (!sensor.begin()) {
    Serial.println("VL53L1X absent. Vérifier le bus I2C interne.");
    while (true) {
      delay(1000);
    }
  }

  sensor.startRanging();
  Serial.println("VL53L1X : alarme de proximité");
}

void loop() {
  if (!sensor.dataReady()) {
    delay(20);
    return;
  }

  uint16_t distance = sensor.distanceMm();
  bool objectClose = distance > 0 && distance < ALARM_THRESHOLD_MM;

  Serial.print("Distance : ");
  Serial.print(distance);
  Serial.println(" mm");

  if (objectClose) {
    // De 1500 Hz (tout près) à 505 Hz (à 199 mm)
    tone(SPEAKER, 1500 - 5 * distance);
  } else {
    noTone(SPEAKER);
  }

  delay(50);
}
