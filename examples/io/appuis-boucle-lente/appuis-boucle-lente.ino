// Croquis de la page du wiki « Ne perdre aucun appui (docs/software/arduino/explorer/led-boutons/boutons/appuis-brefs.md) ».

#include <SteamiButtons.h>

SteamiButtons boutons;

void setup() {
  Serial.begin(115200);
  boutons.begin();
  boutons.getPresses(SteamiButton::A);  // première lecture : le compte part d'ici
  Serial.println("Taper plusieurs fois sur A ou sur UP");
}

void loop() {
  delay(1000);  // une boucle lente : la carte fait autre chose pendant ce temps
  uint8_t a = boutons.getPresses(SteamiButton::A);
  uint8_t haut = boutons.getPresses(SteamiButton::UP);
  Serial.print("A : ");
  Serial.print(a);
  Serial.print(" appui(s), UP : ");
  Serial.print(haut);
  Serial.println(" appui(s)");
}
