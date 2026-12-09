// Jumeau Arduino de l'exemple MicroPython carte/version (version en blocs de la page « Reconnaître la carte » du wiki, docs/software/blocs/carte.md).
// Affiche une fois, sur l'écran et sur la console série, la révision de la carte et si elle a un capteur de distance.

#include <SteamiBoard.h>
#include <SteamiScreen.h>

SteamiScreen ecran;

void setup() {
  Serial.begin(115200);
  ecran.begin();

  ecran.clear();
  Serial.println(Steami.releaseName());
  ecran.title(Steami.releaseName());
  if (Steami.has(SteamiFunction::DISTANCE)) {
    ecran.subtitle("distance : oui");
  } else {
    ecran.subtitle("distance : non");
  }
  ecran.show();
}

void loop() {}
