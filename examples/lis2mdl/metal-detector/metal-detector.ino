// Détecteur de métaux : détecte un objet métallique proche d'après les variations de l'intensité
// du champ magnétique. Mesure une référence, puis écrit en boucle une alerte (avec une barre
// d'intensité) quand l'intensité s'en écarte nettement. Le buzzer fait un bip d'autant plus aigu et
// long que le champ est perturbé, comme un vrai détecteur de métaux.
//
// La boucle attend la fin de chaque bip, qui est toujours suivi de 100 ms de silence : les bips ne
// se fondent jamais en une seule note.
// Reprend l'exemple MetalDetector de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiLIS2MDL.h>

#ifndef SPEAKER
#define SPEAKER LED_BUILTIN
#endif

static constexpr uint16_t BASELINE_SAMPLES = 30;
static constexpr uint16_t BASELINE_DELAY_MS = 100;

static constexpr float MIN_ALERT_DELTA_UT = 8.0f;
static constexpr float MAX_ALERT_DELTA_UT = 60.0f;
static constexpr uint8_t BAR_WIDTH = 20;

SteamiLIS2MDL magnetometer(Steami.wire());  // le bus I2C interne de la carte

static float baselineUt = 0.0f;

// Barre de texte simple pour l'intensité de l'alerte, BAR_WIDTH caractères.
static void printBar(float value, float maxValue) {
  float clamped = min(max(value, 0.0f), maxValue);
  uint8_t filled = static_cast<uint8_t>((clamped / maxValue) * BAR_WIDTH);
  for (uint8_t i = 0; i < BAR_WIDTH; ++i) {
    Serial.print(i < filled ? '#' : '-');
  }
}

// Bipe plus aigu et plus long quand la perturbation magnétique est plus grande.
static void alertTone(float deltaUt) {
  float normalized = min(deltaUt, MAX_ALERT_DELTA_UT) / MAX_ALERT_DELTA_UT;
  uint16_t frequency = static_cast<uint16_t>(800 + normalized * 2200);  // de 800 à 3000 Hz
  uint16_t durationMs = static_cast<uint16_t>(40 + normalized * 80);
  tone(SPEAKER, frequency, durationMs);
  delay(durationMs);
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
  }

  if (!magnetometer.begin()) {
    Serial.println("LIS2MDL non détecté. Vérifier le bus I2C interne.");
    while (true) {
      delay(1000);
    }
  }

  Serial.println("Exemple de détecteur de métaux LIS2MDL");
  Serial.println("Garder la carte loin de tout métal pendant la mesure de référence.");
  Serial.println();

  float sum = 0.0f;
  for (uint16_t i = 0; i < BASELINE_SAMPLES; ++i) {
    sum += magnetometer.magnitudeUt();
    delay(BASELINE_DELAY_MS);
  }
  baselineUt = sum / BASELINE_SAMPLES;

  Serial.print("Intensité de référence : ");
  Serial.print(baselineUt, 2);
  Serial.println(" uT");
  Serial.println("Approcher un objet métallique du capteur.");
  Serial.println();
}

void loop() {
  float magnitude = magnetometer.magnitudeUt();
  float delta = fabsf(magnitude - baselineUt);
  bool alert = delta >= MIN_ALERT_DELTA_UT;

  Serial.print(alert ? "ALERTE" : "CALME ");
  Serial.print("  |B|=");
  Serial.print(magnitude, 2);
  Serial.print(" uT  ecart=");
  Serial.print(delta, 2);
  Serial.print(" uT  [");
  printBar(delta, MAX_ALERT_DELTA_UT);
  Serial.println("]");

  if (alert) {
    alertTone(delta);
  } else {
    delay(100);
  }

  delay(100);
}
