// Croquis de la page du wiki « Les formes (docs/software/arduino/explorer/ecran/dessiner/formes.md) ».

// Dessine des formes placées à partir du centre et du rayon de l'écran,
// pour que la scène soit la même sur les trois releases.

#include <SteamiScreen.h>

SteamiScreen ecran;

void setup() {
  Serial.begin(115200);
  if (!ecran.begin()) {                          // en premier : l'image prend beaucoup de mémoire
    Serial.print("Pas d'écran : ");
    Serial.println(ecran.error());
    return;
  }
  const int16_t cx = ecran.centerX();            // 64 sur une V1a ou une V1b, 120 sur une V1c
  const int16_t cy = ecran.centerY();
  const int16_t r = ecran.radius();              // 64 ou 120

  ecran.clear();
  ecran.circle(cx, cy, r - 1, STEAMI_DARK);                  // le bord de l'écran rond
  ecran.line(cx - r, cy, cx + r, cy, STEAMI_GREEN);          // diamètre horizontal
  ecran.line(cx, cy - r, cx, cy + r, STEAMI_GREEN);          // diamètre vertical
  ecran.rect(cx - r / 2, cy - r / 2, r, r, STEAMI_BLUE);     // carré autour du centre
  ecran.circle(cx, cy, r / 4, STEAMI_YELLOW, true);          // disque plein au centre
  ecran.rect(cx + r / 2, cy + r / 4, r / 4, r / 4, STEAMI_WHITE, true);
  ecran.pixel(cx - r / 2 - 4, cy - r / 2 - 4, STEAMI_WHITE);
  ecran.show();
}

void loop() {}
