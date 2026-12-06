// Boussole à plat avec le LIS2MDL : écrit le cap et la direction cardinale sur le moniteur série
// et les affiche sur l'OLED SSD1327 de la carte.
//
// Révisions de la carte : l'OLED SSD1327 n'est présent que sur les STeaMi V1a et V1b. La V1c a un
// écran couleur GC9A01, que ce croquis ne pilote pas : sur V1c, lire le cap sur le moniteur série
// (115200 bauds). Le SSD1327 n'affiche pas les accents, d'où les textes de l'écran sans accent.
// Reprend l'exemple DigitalCompass de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiLIS2MDL.h>
#include <SteamiSSD1327.h>

SteamiLIS2MDL magnetometer(Steami.wire());  // le bus I2C interne de la carte
SteamiSSD1327 display;

static bool hasDisplay = false;

static void showOnDisplay(float headingDeg, const char* direction) {
  if (!hasDisplay) {
    return;
  }

  // String(float, decimals) évite printf("%f"), que newlib-nano
  // ne gère pas par défaut.
  String line = String(headingDeg, 1) + " deg";

  display.fill(0);
  display.text("Boussole", 36, 24, 15);
  display.text(line.c_str(), 28, 56, 12);
  display.text(direction, 56, 88, 15);
  display.show();
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
  }

  hasDisplay = display.begin();
  if (hasDisplay) {
    display.fill(0);
    display.text("Demarrage", 32, 48, 15);
    display.text("boussole...", 24, 64, 15);
    display.show();
  } else {
    Serial.println("Écran SSD1327 introuvable, sortie série seulement.");
  }

  if (!magnetometer.begin()) {
    Serial.println("LIS2MDL non détecté. Vérifier le bus I2C interne.");
    while (true) {
      delay(1000);
    }
  }

  magnetometer.setContinuous(50);
  magnetometer.setHeadingFilter(0.2f);

  delay(1000);

  Serial.println(
      "Faire tourner la carte à plat sur un tour complet pour la calibration, pendant environ 25 "
      "secondes...");
  if (hasDisplay) {
    display.fill(0);
    display.text("Calibration", 20, 48, 15);
    display.text("a plat", 40, 64, 12);
    display.show();
  }
  if (!magnetometer.calibrateMinmax2d(1000, 20)) {
    Serial.println("Erreur de lecture : calibration inchangée.");
  } else if (magnetometer.unturnedAxis(true) != '\0') {
    Serial.println("Un axe n'a pas assez tourné : réinitialiser la carte et recommencer.");
  } else {
    Serial.println("Calibration terminée.");
  }

  Serial.println("Faire tourner la carte à plat sur un tour complet pour un meilleur résultat.");
  Serial.println("cap_deg,direction");
}

void loop() {
  float heading = magnetometer.headingFlatOnly();
  const char* direction = magnetometer.directionLabel(heading);

  Serial.print(heading, 1);
  Serial.print(',');
  Serial.println(direction);

  showOnDisplay(heading, direction);
  delay(250);
}
