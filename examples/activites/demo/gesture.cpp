// Sous-menu GESTES : affiche le geste de la main vu par l'APDS-9960 ; MENU
// revient au menu (gesture.py).

#include "demo.h"

#include <SteamiGesture.h>

static SteamiGesture gesture;

static void displayGesture(const char* text) {
  screen.clear();
  screen.title("GESTES", STEAMI_WHITE);
  displayLine(text, 50);
  displayLine("MENU : retour", 90);
  screen.show();
}

void gestureMenu() {
  Serial.println("--- GESTES ---");

  // L'APDS-9960 n'est que sur V1a et V1b : sur une V1c, begin() renvoie false.
  if (!gesture.begin()) {
    Serial.print("Pas de capteur de gestes : ");
    Serial.println(gesture.error());
    displayGesture("Pas de capteur");
    while (!buttons.wasPressed(SteamiButton::MENU)) {
      delay(10);
    }
    return;
  }

  displayGesture("Passer la main");
  while (!buttons.wasPressed(SteamiButton::MENU)) {
    SteamiGesture::Direction direction = gesture.read(200);
    if (direction != SteamiGesture::NONE) {
      const char* name = SteamiGesture::name(direction);
      Serial.print("Geste : ");
      Serial.println(name);
      displayGesture(name);
    }
  }
}
