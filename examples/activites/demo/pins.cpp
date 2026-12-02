// Écran, boutons et capteurs de la carte, et les aides communes aux menus
// (pins.py du programme MicroPython). Les LED, les boutons et le haut-parleur
// gardent les noms de broches de la carte : LED_RED, A_BUTTON, SPEAKER...

#include "demo.h"

#include <math.h>

// Les classes STeaMi choisissent la bonne puce selon la version de la carte
// (V1a, V1b ou V1c). Les créer ne touche pas au matériel.
SteamiScreen screen;
SteamiButtons buttons;
SteamiDistance distance;
SteamiTemperature temperature;
SteamiHumidity humidity;
SteamiLight light;

int k() {
  int f = (screen.width() + 64) / 128;
  return f < 1 ? 1 : f;
}

int u(int v128) {
  return v128 * screen.width() / 128;
}

SteamiButton waitForButton() {
  for (;;) {
    SteamiButton b = buttons.waitForPress();
    if (b == SteamiButton::A || b == SteamiButton::B || b == SteamiButton::MENU) {
      return b;
    }
  }
}

void displayMenu(const char* name, const char* const* items, int n, int index) {
  screen.clear();
  screen.title(name, STEAMI_WHITE);
  screen.menu(items, n, index);
  screen.show();
}

void displayLine(const char* text, int y128, SteamiRgb color) {
  // Une cellule fait 8 px de large sur les deux écrans et textHeight() px de
  // haut (police 8x8 sur 128 px, Spleen 8x16 sur 240 px). Sur l'écran rond, la
  // ligne garde les caractères qui tiennent dans le cercle à cette hauteur.
  int y = u(y128);
  long r = screen.radius();
  int cy = screen.centerY();
  long d = max(abs(y - cy), abs(y + screen.textHeight() - 1 - cy));
  long reste = r * r - d * d;
  int room = 2 * (int)sqrtf(reste > 0 ? reste : 0) - 2 * k();
  int glyphes = room > 0 ? room / 8 : 0;

  // Copie des `glyphes` premiers caractères (UTF-8 : un caractère peut faire
  // plusieurs octets).
  char coupe[64];
  size_t n = 0;
  int vus = 0;
  for (const char* p = text; *p != '\0' && n < sizeof coupe - 1; p++) {
    bool debut = (*p & 0xC0) != 0x80;
    if (debut && vus++ == glyphes) break;
    coupe[n++] = *p;
  }
  coupe[n] = '\0';
  screen.text(coupe, (screen.width() - screen.textWidth(coupe)) / 2, y, color);
}

int wrapIndex(int index, int n) {
  if (index >= n) return 0;
  if (index < 0) return n - 1;
  return index;
}
