// Sous-menu BOUTONS : affiche le bouton appuyé ; MENU revient au menu
// (button.py).
//
// Correction : l'original affichait « MENU » puis revenait aussitôt au menu,
// si bien que « MENU » ne se voyait pas ; il reste ici affiché une demi-seconde.

#include "demo.h"

static void displayPressed(const char* button) {
  screen.clear();
  screen.title("BOUTONS", STEAMI_WHITE);
  screen.text(button, SteamiAt::CENTER, STEAMI_WHITE);
  screen.show();
}

void buttonMenu() {
  screen.clear();
  screen.title("BOUTONS", STEAMI_WHITE);
  screen.show();

  Serial.println("--- BOUTONS ---");

  for (;;) {
    SteamiButton btn = waitForButton();
    if (btn == SteamiButton::A) {
      Serial.println("Bouton A appuyé");
      displayPressed("A");
    } else if (btn == SteamiButton::B) {
      Serial.println("Bouton B appuyé");
      displayPressed("B");
    } else if (btn == SteamiButton::MENU) {
      Serial.println("Bouton MENU appuyé");
      displayPressed("MENU");
      delay(500);
      break;
    }
  }
}
