// Croquis de la page du wiki « Pilotes SSD1327 et GC9A01 (docs/software/arduino/explorer/ecran/pilotes/index.md) ».

#include <SteamiSSD1327.h>

SteamiSSD1327 oled;

void setup() {
  oled.begin();
  oled.fill(0);                       // 0 = noir, 15 = blanc
  oled.text("Bonjour !", 30, 60, 15);
  oled.show();                        // envoie l'image à l'écran
}

void loop() {}
