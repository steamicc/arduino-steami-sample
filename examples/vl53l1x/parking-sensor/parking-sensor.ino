// Télémètre : le radar de recul.
//
// Le buzzer bipe de plus en plus vite quand un objet s'approche, comme le radar
// de recul d'une voiture. La pause entre deux bips va de 700 ms (objet à
// 200 mm) à 10 ms (objet à 10 mm). Au-delà de 200 mm, ou quand le capteur ne
// voit rien (distance 0), le buzzer reste muet. Le moniteur série (115200
// bauds) écrit chaque mesure.
//
// Chaque bip est un tone() de 20 ms : il s'arrête tout seul, sans bloquer, et
// le capteur continue d'être lu entre deux bips.
//
// Le télémètre VL53L1X est sur le bus I2C interne de la carte (Steami.wire()),
// sur toutes les révisions. Aucun branchement externe.
// Reprend l'exemple ParkingSensor de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiVL53L1X.h>

#ifndef SPEAKER
#define SPEAKER LED_BUILTIN
#endif

constexpr uint16_t MIN_DISTANCE_MM = 10;
constexpr uint16_t MAX_DISTANCE_MM = 200;
constexpr uint16_t MIN_BEEP_DELAY_MS = 10;
constexpr uint16_t MAX_BEEP_DELAY_MS = 700;
constexpr uint16_t BEEP_DURATION_MS = 20;
constexpr uint16_t BEEP_TONE_HZ = 1600;

SteamiVL53L1X sensor(Steami.wire());  // le bus I2C interne de la carte

static unsigned long lastBeepMs = 0;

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
  Serial.println("VL53L1X : radar de recul");
}

void loop() {
  if (!sensor.dataReady()) {
    delay(20);
    return;
  }

  uint16_t distance = sensor.distanceMm();
  Serial.print("Distance : ");
  Serial.print(distance);
  Serial.println(" mm");

  // Rien à portée : rester muet.
  if (distance == 0 || distance > MAX_DISTANCE_MM) {
    noTone(SPEAKER);
    delay(50);
    return;
  }

  // Plus l'objet est proche, plus la pause entre deux bips est courte.
  distance = constrain(distance, MIN_DISTANCE_MM, MAX_DISTANCE_MM);
  uint16_t beepDelayMs =
    map(distance, MIN_DISTANCE_MM, MAX_DISTANCE_MM, MIN_BEEP_DELAY_MS, MAX_BEEP_DELAY_MS);

  if (millis() - lastBeepMs >= beepDelayMs) {
    tone(SPEAKER, BEEP_TONE_HZ, BEEP_DURATION_MS);
    lastBeepMs = millis();
  }
}
