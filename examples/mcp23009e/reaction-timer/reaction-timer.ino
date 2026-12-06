// Chronomètre de réaction : mesurer en combien de temps la flèche HAUT du
// D-PAD est appuyée après l'allumage de la LED rouge. La LED s'allume après
// un délai aléatoire entre 300 et 1500 ms ; le temps de réaction s'écrit sur
// le moniteur série (115200 bauds).
//
// La flèche HAUT est une entrée de l'extenseur MCP23009E, sur le bus I2C
// interne de la carte (Steami.wire()). Aucun branchement externe.
// Reprend l'exemple ReactionTimer de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiMCP23009E.h>

// Sans broche d'interruption : INT_EXPANDER (PB0) partage la ligne EXTI 0 avec MENU_BUTTON (PA0).
SteamiMCP23009E expander(Steami.wire(), RST_EXPANDER, MCP23009_I2C_ADDR);

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
  }

  expander.begin();

  expander.setup(MCP23009_BTN_UP, MCP23009_DIR_INPUT, MCP23009_PULLUP);

  pinMode(LED_RED, OUTPUT);
  randomSeed(analogRead(0));
}

void loop() {
  while (expander.getLevel(MCP23009_BTN_UP) == MCP23009_LOGIC_LOW) {
    delay(10);
  }

  delay(random(300, 1500));
  digitalWrite(LED_RED, HIGH);
  uint32_t startTime = millis();
  while (true) {
    if (expander.getLevel(MCP23009_BTN_UP) == MCP23009_LOGIC_LOW) {
      uint32_t reactionTime = millis() - startTime;
      digitalWrite(LED_RED, LOW);
      Serial.println("Temps de réaction : " + String(reactionTime) + " ms");
      break;
    }
  }
  delay(2000);
}
