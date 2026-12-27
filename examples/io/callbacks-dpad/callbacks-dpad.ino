// Croquis de la page du wiki « Réagir au D-PAD avec des fonctions (docs/software/arduino/explorer/led-boutons/boutons/dpad.md) ».

// Callbacks du D-PAD : la flèche HAUT est comptée de deux façons, par un
// callback interruptOnFalling() de l'extenseur et par wasPressed(). Les deux
// nombres sont écrits sur le port série (115200 bauds) quand l'un change.

#include <SteamiBoard.h>
#include <SteamiButtons.h>

SteamiButtons boutons;
volatile uint32_t appuisCallback = 0;  // modifié dans le callback
uint32_t appuisWasPressed = 0;
uint32_t dernierCallback = 0;
uint32_t dernierWasPressed = 0;

void setup() {
  Serial.begin(115200);
  boutons.begin();
  // L'extenseur partagé uniquement : ne pas créer un second SteamiMCP23009E.
  SteamiMCP23009E* e = Steami.mcp23009e();  // nullptr si l'extenseur ne répond pas
  if (e == nullptr) {
    Serial.println("Extenseur MCP23009E non détecté");
    while (true) {}
  }
  e->interruptOnFalling(MCP23009_BTN_UP, [] { appuisCallback++; });
  Serial.println("Appuyer sur HAUT (flèche du D-PAD).");
}

void loop() {
  // Le callback est appelé pendant cet appel (et celui de wasPressed()).
  if (boutons.wasPressed(SteamiButton::UP)) {
    appuisWasPressed++;
  }
  uint32_t cb = appuisCallback;
  if (cb != dernierCallback || appuisWasPressed != dernierWasPressed) {
    dernierCallback = cb;
    dernierWasPressed = appuisWasPressed;
    Serial.print("HAUT : callback ");
    Serial.print(cb);
    Serial.print(", wasPressed ");
    Serial.println(appuisWasPressed);
  }
  delay(5);
}
