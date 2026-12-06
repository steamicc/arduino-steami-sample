// Thérémine de lumière : la lumière ambiante règle la hauteur du buzzer de la carte.
//
// Le canal de lumière claire est placé sur une gamme pentatonique (15 notes, de 131 à 880 Hz).
// Couvrir complètement le capteur coupe le son. Le moniteur série (115200 bauds) écrit la lumière
// et la fréquence, ou « Muet ». L'APDS-9960 n'est présent que sur V1a/V1b.
//
// Reprend l'exemple LightTheremin de la bibliothèque STeaMi (arduino-steami-lib).

#include <STeaMi.h>
#include <SteamiAPDS9960.h>
#include <SteamiBoard.h>

SteamiAPDS9960 sensor(Steami.wire());  // le bus I2C interne de la carte

static const int BUZZER_PIN = SPEAKER;

static const uint16_t MIN_LIGHT = 45;
static const uint16_t MAX_LIGHT = 570;
static const uint32_t SAMPLE_PERIOD_MS = 20;
static const uint32_t PRINT_PERIOD_MS = 200;

static const uint16_t PENTATONIC_NOTES[] = {
    131, 147, 165, 196, 220, 262, 294, 330, 392, 440, 523, 587, 659, 784, 880,
};

static const size_t NOTE_COUNT = sizeof(PENTATONIC_NOTES) / sizeof(PENTATONIC_NOTES[0]);

uint32_t lastSampleMs = 0;
uint32_t lastPrintMs = 0;
uint16_t activeFrequency = 0;

uint16_t clampLight(uint16_t value) {
  if (value < MIN_LIGHT) return MIN_LIGHT;
  if (value > MAX_LIGHT) return MAX_LIGHT;
  return value;
}

uint16_t lightToFrequency(uint16_t light) {
  if (light < MIN_LIGHT) return 0;

  uint16_t clamped = clampLight(light);
  uint32_t range = MAX_LIGHT > MIN_LIGHT ? MAX_LIGHT - MIN_LIGHT : 1;

  size_t index =
      static_cast<size_t>((static_cast<uint32_t>(clamped - MIN_LIGHT) * (NOTE_COUNT - 1)) / range);

  return PENTATONIC_NOTES[index];
}

void setBuzzerFrequency(uint16_t frequency) {
  if (frequency == activeFrequency) return;

  activeFrequency = frequency;

  if (frequency == 0) {
    noTone(BUZZER_PIN);
  } else {
    tone(BUZZER_PIN, frequency);
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000);

  pinMode(BUZZER_PIN, OUTPUT);

  if (!sensor.begin()) {
    Serial.println("APDS9960 non détecté.");
    while (true) delay(1000);
  }

  sensor.enableLightSensor(false);

  Serial.println("=======================");
  Serial.println("  Thérémine de lumière ");
  Serial.println("=======================");
  Serial.println("Bouger la main au-dessus du capteur.");
  Serial.println("Le couvrir complètement coupe le son.");
}

void loop() {
  uint32_t now = millis();
  uint32_t elapsed = now - lastSampleMs;
  if (elapsed < SAMPLE_PERIOD_MS) {
    delay(SAMPLE_PERIOD_MS - elapsed);
    return;
  }

  lastSampleMs = now;

  uint16_t light = 0;
  if (!sensor.ambientLight(light)) {
    setBuzzerFrequency(0);
    return;
  }

  uint16_t frequency = lightToFrequency(light);
  setBuzzerFrequency(frequency);

  if (now - lastPrintMs >= PRINT_PERIOD_MS) {
    lastPrintMs = now;

    Serial.print("Lumière : ");
    Serial.print(light);
    Serial.print(" | ");

    if (frequency == 0) {
      Serial.println("Muet");
    } else {
      Serial.print("Fréquence : ");
      Serial.print(frequency);
      Serial.println(" Hz");
    }
  }
}
