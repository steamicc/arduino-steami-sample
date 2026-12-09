// Jumeau Arduino de l'exemple MicroPython distance/proximite (version en blocs de la page « Distance » du wiki, docs/software/blocs/capteurs/distance.md).
// Allume la LED rouge quand un objet passe à moins de 10 cm (100 mm) du capteur, l'éteint sinon.

#include <SteamiLed.h>
#include <SteamiProximity.h>

SteamiProximity proximite;
SteamiLed led;

void setup() {
  proximite.begin();
}

void loop() {
  if (proximite.isNear(100)) {
    led.on(SteamiLed::RED);
  } else {
    led.off(SteamiLed::RED);
  }
  delay(100);
}
