// Démo à menus qui fait le tour de la carte : LED, boutons, mélodies, capteurs,
// gestes, démos graphiques, et échange BLE de distance entre cartes STeaMi.
// Portage du programme activites/demo/main.py de micropython-steami-sample (et de ses
// modules pins, led, button, buzzer, sensors, gesture, screen, ble et
// advertizing, un fichier .cpp chacun ici).
//
// A et B parcourent le menu, MENU entre dans un sous-menu ; dans un sous-menu,
// MENU choisit l'élément, QUITTER (ou MENU dans les démos) revient au menu.
// Textes à l'écran et messages du port série en français, comme l'original.
//
// Sur une V1c, le capteur de lumière et de gestes (APDS-9960) manque :
// CAPTEURS affiche « Lum: 0 » et GESTES affiche « Pas de capteur ».
//
// Écarts avec l'original : la boucle d'asyncio devient des sous-menus qui
// attendent un bouton (SteamiButtons::waitForPress, qui demande de relâcher le
// bouton avant un nouvel appui) et, pour les démos et l'échange BLE, des
// boucles rythmées par millis() qui surveillent MENU. Bogues de l'original
// corrigés : voir l'en-tête de chaque fichier.

#include "demo.h"

const char* const MENU_ITEMS[] = {"LED", "BOUTONS", "BUZZER", "CAPTEURS", "GESTES", "ÉCRAN", "BLE"};
const int MENU_COUNT = sizeof MENU_ITEMS / sizeof MENU_ITEMS[0];

int menuIndex = 0;

void runMenu(int index) {
  switch (index) {
    case 0: ledMenu(); break;
    case 1: buttonMenu(); break;
    case 2: buzzerMenu(); break;
    case 3: sensorMenu(); break;
    case 4: gestureMenu(); break;
    case 5: screenMenu(); break;
    case 6: bleMenu(); break;
  }
}

void setup() {
  Serial.begin(115200);
  screen.begin();  // en premier : réserve la mémoire de l'image
  buttons.begin();

  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);
  pinMode(SPEAKER, OUTPUT);

  distance.begin();
  temperature.begin();
  humidity.begin();
  light.begin();  // absent sur V1c : light.read() renvoie alors 0

  bleBegin();  // le programme MicroPython active le BLE dès le démarrage
  advBegin();
}

void loop() {
  displayMenu("MENU", MENU_ITEMS, MENU_COUNT, menuIndex);
  Serial.print("> ");
  Serial.println(MENU_ITEMS[menuIndex]);

  SteamiButton btn = waitForButton();
  if (btn == SteamiButton::A) {
    menuIndex--;
  } else if (btn == SteamiButton::B) {
    menuIndex++;
  } else if (btn == SteamiButton::MENU) {
    runMenu(menuIndex);
    Serial.println("--- MENU PRINCIPAL ---");
  }
  menuIndex = wrapIndex(menuIndex, MENU_COUNT);
}
