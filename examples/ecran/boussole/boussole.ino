// Croquis de la page du wiki « Écran (docs/software/arduino/ecran.md) ».

// Croquis de la page du wiki « Écran (docs/software/arduino/ecran.md) ».

#include <SteamiCompass.h>
#include <SteamiButtons.h>
#include <SteamiScreen.h>

SteamiScreen ecran;
SteamiCompass boussole;
SteamiButtons boutons;

void setup() {
  Serial.begin(115200);
  ecran.begin();      // d'abord l'écran : son image demande un grand bloc de mémoire
  boussole.begin();
  boutons.begin();
}

void loop() {
  // une tape brève sur MENU faite pendant le dessin est retrouvée à la lecture suivante
  if (boutons.wasPressed(SteamiButton::MENU)) {
    Serial.println("Calibration : tourner la carte dans tous les sens pendant 12 s");
    boussole.calibrate(12);
    Serial.println("Calibration terminée");
  }

  ecran.clear();
  ecran.compass(boussole.heading());  // l'aiguille montre le nord ; NAN : rose sans aiguille
  ecran.show();
}
