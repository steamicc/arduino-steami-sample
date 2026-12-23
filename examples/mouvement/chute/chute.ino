// Joue un la (880 Hz, 300 ms) sur le buzzer tant que l'accéléromètre détecte une chute libre.

#include <SteamiAccelerometer.h>

SteamiAccelerometer accelerometre;

void setup() {
  accelerometre.begin();
}

void loop() {
  if (accelerometre.isFalling()) {
    tone(SPEAKER, 880, 300);  // ne bloque pas : le test continue
  }
}
