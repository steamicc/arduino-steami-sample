// Croquis de la page du wiki « Écran (docs/software/arduino/ecran.md) ».

// Croquis de la page du wiki « Écran (docs/software/arduino/ecran.md) ».

#include <SteamiScreen.h>

SteamiScreen ecran;

const uint32_t DEPART = 14 * 3600UL + 30 * 60;   // 14:30:00, l'heure du démarrage

void setup() {
  Serial.begin(115200);
  ecran.begin();
}

void loop() {
  uint32_t s = DEPART + millis() / 1000;          // secondes depuis minuit
  ecran.clear();
  ecran.watch((s / 3600) % 24, (s / 60) % 60, s % 60);
  ecran.show();
  delay(500);
}
