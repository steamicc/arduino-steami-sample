// Sous-menu LED : allume ou éteint la LED rouge, bleue ou verte (led.py).

#include "demo.h"

static const char* const LEDS[] = {"ROUGE", "BLEU", "VERT", "QUITTER"};
static const int LED_COUNT = sizeof LEDS / sizeof LEDS[0];

static void toggle(uint32_t pin) {
  digitalWrite(pin, !digitalRead(pin));
}

static void runLed(int ledIndex) {
  switch (ledIndex) {
    case 0: toggle(LED_RED); break;
    case 1: toggle(LED_BLUE); break;
    case 2: toggle(LED_GREEN); break;
  }
}

void ledMenu() {
  Serial.println("--- LED ---");

  int ledIndex = 0;
  for (;;) {
    displayMenu("LED", LEDS, LED_COUNT, ledIndex);
    Serial.print("> ");
    Serial.println(LEDS[ledIndex]);

    SteamiButton btn = waitForButton();
    if (btn == SteamiButton::A) {
      ledIndex--;
    } else if (btn == SteamiButton::B) {
      ledIndex++;
    } else if (btn == SteamiButton::MENU) {
      if (ledIndex == LED_COUNT - 1) break;  // QUITTER
      runLed(ledIndex);
    }
    ledIndex = wrapIndex(ledIndex, LED_COUNT);
  }
}
