// Jumeau Arduino de l'exemple MicroPython activites/calibration-verifier-cap (version en blocs de la page « Calibrer les capteurs » du wiki, docs/software/blocs/activites/calibration.md).
// Étalonne la boussole pendant 12 secondes, puis dessine une rose des vents qui suit le cap.

#include <SteamiCompass.h>
#include <SteamiScreen.h>

SteamiScreen ecran;
SteamiCompass boussole;

void setup() {
  ecran.begin();
  boussole.begin();

  ecran.clear();
  ecran.title("Tourner");  // tourner lentement la carte dans toutes les directions
  ecran.show();
  boussole.calibrate();    // 12 secondes par défaut
}

void loop() {
  ecran.clear();
  ecran.compass(boussole.heading());
  ecran.show();
  delay(200);
}
