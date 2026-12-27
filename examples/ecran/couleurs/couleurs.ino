// Croquis de la page du wiki « Les couleurs (docs/software/arduino/explorer/ecran/dessiner/couleurs.md) ».

// Dessine neuf bandes de couleur, dont l'orange, qui n'a pas de constante.

#include <SteamiScreen.h>

SteamiScreen ecran;

const SteamiRgb ORANGE(255, 165, 0);   // sans constante dans la bibliothèque
const SteamiRgb COULEURS[] = {STEAMI_WHITE, STEAMI_LIGHT, STEAMI_GRAY,
                              STEAMI_DARK,  STEAMI_RED,   STEAMI_GREEN,
                              STEAMI_BLUE,  STEAMI_YELLOW, ORANGE};
const int NOMBRE = sizeof(COULEURS) / sizeof(COULEURS[0]);

void setup() {
  Serial.begin(115200);
  if (!ecran.begin()) {                          // en premier : l'image prend beaucoup de mémoire
    Serial.print("Pas d'écran : ");
    Serial.println(ecran.error());
    return;
  }
  const int16_t bande = ecran.u(10);                // 10 pixels sur l'écran de 128, 18 sur celui de 240
  const int16_t haut = ecran.centerY() - NOMBRE * bande / 2;

  ecran.clear();
  for (int i = 0; i < NOMBRE; i++) {
    ecran.rect(0, haut + i * bande, ecran.width(), bande, COULEURS[i], true);
  }
  ecran.show();
}

void loop() {}
