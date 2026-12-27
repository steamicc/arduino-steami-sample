// Croquis de la page du wiki « Le cap, carte à plat (docs/software/arduino/explorer/mouvement/boussole/a-plat.md) ».

#include <SteamiCompass.h>
#include <SteamiButtons.h>

SteamiCompass boussole;
SteamiButtons boutons;

unsigned long dernierAffichage = 0;

void setup() {
  Serial.begin(115200);
  boussole.begin();
  boutons.begin();
}

void loop() {
  // une tape brève sur MENU faite entre deux lectures est retrouvée à la lecture suivante
  if (boutons.wasPressed(SteamiButton::MENU)) {
    Serial.println("Calibration : tourner la carte dans tous les sens pendant 12 s");
    if (boussole.calibrate(12)) {
      Serial.println("Calibration terminée");
    } else {
      Serial.println("Calibration ratée : recommencer, en tournant la carte dans tous les sens");
    }
  }

  if (millis() - dernierAffichage >= 500) {  // affichage deux fois par seconde
    dernierAffichage = millis();
    float cap = boussole.heading();
    Serial.print("Cap : ");
    if (isnan(cap)) {
      Serial.print("nan");
    } else {
      Serial.print(lroundf(cap) % 360);  // arrondi au degré : 359,6 s'affiche 0, jamais 360
    }
    Serial.print(" deg (");
    Serial.print(boussole.direction());
    Serial.println(")");
  }
  delay(5);
}
