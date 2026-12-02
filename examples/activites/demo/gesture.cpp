// Sous-menu GESTURE : affiche le geste de la main vu par l'APDS-9960 ; MENU
// revient au menu (gesture.py).

#include "demo.h"

#include <SteamiGesture.h>

static SteamiGesture gesture;

static void displayGesture(const char* text) {
  screen.clear();
  screen.title("GESTURE", STEAMI_WHITE);
  displayLine(text, 50);
  displayLine("MENU: back", 90);
  screen.show();
}

void gestureMenu() {
  Serial.println("--- GESTURE ---");

  // L'APDS-9960 n'est que sur V1a et V1b : sur une V1c, begin() renvoie false.
  if (!gesture.begin()) {
    Serial.print("No gesture sensor: ");
    Serial.println(gesture.error());
    displayGesture("No sensor");
    while (!buttons.wasPressed(SteamiButton::MENU)) {
      delay(10);
    }
    return;
  }

  displayGesture("Move a hand");
  while (!buttons.wasPressed(SteamiButton::MENU)) {
    SteamiGesture::Direction direction = gesture.read(200);
    if (direction != SteamiGesture::NONE) {
      const char* name = SteamiGesture::name(direction);
      Serial.print("Gesture: ");
      Serial.println(name);
      displayGesture(name);
    }
  }
}
