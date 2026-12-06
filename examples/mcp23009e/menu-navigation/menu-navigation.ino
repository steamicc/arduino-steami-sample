// Petit menu sur l'écran de la carte, piloté par les flèches du D-PAD lues
// avec le pilote MCP23009E.
//
//   HAUT / BAS -> se déplacer dans le menu (la sélection fait le tour)
//   DROITE     -> ouvrir l'élément sélectionné
//   GAUCHE     -> revenir au menu
//
// Le menu liste trois éléments, chacun avec une valeur fixe : Batterie
// 4.01 V, Pression 1013 hPa et Humidité 48.6 %. Ouvrir un élément affiche sa
// valeur et son unité ; aucun capteur n'est lu. Un appui compte quand il est
// relâché.
//
// L'écran est un SteamiScreen : l'OLED SSD1327 sur V1a/V1b, le TFT rond
// GC9A01 sur V1c, choisis d'après la révision de la carte. screen.begin()
// vient en premier dans setup() : le tampon d'image de la V1c fait
// 115 200 octets d'un seul bloc, plus facile à obtenir tant que le tas est vide.
//
// Les quatre flèches du D-PAD sont des entrées de l'extenseur MCP23009E, sur
// le bus I2C interne de la carte (Steami.wire()). Aucun branchement externe.
// Reprend l'exemple MenuNavigation de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiMCP23009E.h>
#include <SteamiScreen.h>

SteamiScreen screen;
// Sans broche d'interruption : INT_EXPANDER (PB0) partage la ligne EXTI 0 avec MENU_BUTTON (PA0).
SteamiMCP23009E expander(Steami.wire(), RST_EXPANDER, MCP23009_I2C_ADDR);

struct DpadButton {
  uint8_t pin;
  const char* name;
};

static const DpadButton kButtons[] = {
  {MCP23009_BTN_UP, "HAUT"},
  {MCP23009_BTN_DOWN, "BAS"},
  {MCP23009_BTN_LEFT, "GAUCHE"},
  {MCP23009_BTN_RIGHT, "DROITE"},
};

// Les valeurs sont du texte : l'écran les montre telles quelles (« 4.01 », pas « 4.0 »).
const char* const LABELS[] = {"Batterie", "Pression", "Humidité"};
const char* const VALUES[] = {"4.01", "1013", "48.6"};
const char* const UNITS[] = {"V", "hPa", "%"};
const int ITEM_COUNT = sizeof(LABELS) / sizeof(LABELS[0]);

int selectedIndex = 0;
bool inDetail = false;

bool is_any_pressed() {
  for (const auto& button : kButtons) {
    if (expander.getLevel(button.pin) == MCP23009_LOGIC_LOW) {
      return true;
    }
  }
  return false;
}

void wait_all_released() {
  while (is_any_pressed()) {
    delay(20);
  }
}

// Attend qu'une flèche soit appuyée puis relâchée, et renvoie son nom.
const char* wait_for_button() {
  wait_all_released();
  while (true) {
    for (const auto& button : kButtons) {
      if (expander.getLevel(button.pin) == MCP23009_LOGIC_LOW) {
        while (expander.getLevel(button.pin) == MCP23009_LOGIC_LOW) {
          delay(20);
        }
        return button.name;
      }
    }
    delay(20);
  }
}

void draw_menu(int index) {
  screen.clear();
  screen.title("MENU");
  screen.menu(LABELS, index);
  screen.subtitle("D:OK", "G:Retour");
  screen.show();
}

void draw_detail(int index) {
  screen.clear();
  screen.title(LABELS[index]);
  screen.value(VALUES[index], UNITS[index]);
  screen.subtitle("G:Retour");
  screen.show();
}

void setup() {
  Serial.begin(115200);  // l'écran y signale ses erreurs
  screen.begin();

  expander.begin();

  for (const auto& button : kButtons) {
    expander.setup(button.pin, MCP23009_DIR_INPUT, MCP23009_PULLUP);
  }

  draw_menu(selectedIndex);
}

void loop() {
  const char* button = wait_for_button();

  if (!inDetail) {
    if (strcmp(button, "HAUT") == 0) {
      selectedIndex = (selectedIndex - 1 + ITEM_COUNT) % ITEM_COUNT;
      draw_menu(selectedIndex);
    } else if (strcmp(button, "BAS") == 0) {
      selectedIndex = (selectedIndex + 1) % ITEM_COUNT;
      draw_menu(selectedIndex);
    } else if (strcmp(button, "DROITE") == 0) {
      draw_detail(selectedIndex);
      inDetail = true;
    }
  } else if (strcmp(button, "GAUCHE") == 0) {
    draw_menu(selectedIndex);
    inDetail = false;
  }
}
