// Jauge de batterie : l'alarme de batterie faible.
//
// La LED rouge clignote quand la batterie descend à 20 % ou moins, et le buzzer
// sonne deux fois quand elle tombe à 5 % ou moins. La charge s'écrit sur le
// moniteur série (115200 bauds) à chaque vérification, une fois par seconde.
//
// La jauge BQ27441 est sur le bus I2C interne de la carte ; le pilote utilise
// ce bus, Steami.wire(). Elle ne répond qu'avec une batterie branchée. LED_RED et
// SPEAKER sont exportées par la variante STeaMi. Aucun branchement externe.
// Reprend l'exemple low_battery_alert de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBQ27441.h>
#include <SteamiBoard.h>

SteamiBQ27441 fuelGauge(Steami.wire());  // le bus I2C interne de la carte

// À régler selon l'usage : la LED prévient tôt, le buzzer seulement quand la
// carte est sur le point de s'éteindre.
constexpr uint8_t LOW_BATTERY_PERCENT = 20;
constexpr uint8_t CRITICAL_BATTERY_PERCENT = 5;

// LED_RED et SPEAKER sont exportées par la variante STeaMi.
constexpr int ALERT_LED_PIN = LED_RED;
constexpr int BUZZER_PIN = SPEAKER;

constexpr unsigned int BEEP_FREQUENCY_HZ = 1500;
constexpr uint32_t BEEP_DURATION_MS = 200;
constexpr uint32_t CHECK_PERIOD_MS = 1000;

void blinkLed() {
  digitalWrite(ALERT_LED_PIN, HIGH);
  delay(500);
  digitalWrite(ALERT_LED_PIN, LOW);
}

void beepTwice() {
  for (int i = 0; i < 2; i++) {
    tone(BUZZER_PIN, BEEP_FREQUENCY_HZ, BEEP_DURATION_MS);
    delay(BEEP_DURATION_MS + 100);
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attendre jusqu'à 2 s que le port série USB soit prêt, pour ne pas perdre
    // le message ci-dessous.
  }
  pinMode(ALERT_LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(ALERT_LED_PIN, LOW);

  if (!fuelGauge.begin()) {
    Serial.println("BQ27441 absent : vérifier le câblage.");
    while (true) {
      delay(1000);
    }
  }
}

void loop() {
  uint8_t stateOfCharge = fuelGauge.stateOfCharge();

  Serial.print("Charge : ");
  Serial.print(stateOfCharge);
  Serial.print(" %");

  if (stateOfCharge <= CRITICAL_BATTERY_PERCENT) {
    Serial.println(" - CRITIQUE");
    blinkLed();
    beepTwice();
  } else if (stateOfCharge <= LOW_BATTERY_PERCENT) {
    Serial.println(" - faible");
    blinkLed();
  } else {
    Serial.println();
  }

  delay(CHECK_PERIOD_MS);
}
