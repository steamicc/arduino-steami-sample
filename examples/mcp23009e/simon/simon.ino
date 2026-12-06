// Jeu de mémoire Simon avec le D-PAD du MCP23009E et les LED de la carte.
// Regarder la suite de LED, puis la rejouer sur le D-PAD. La suite s'allonge
// d'une direction à chaque manche ; le score s'écrit sur le moniteur série
// (115200 bauds).
//
// Les flèches du D-PAD sont des entrées de l'extenseur MCP23009E, sur le bus
// I2C interne de la carte (Steami.wire()). Aucun branchement externe.
// Reprend l'exemple SimonGame de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiMCP23009E.h>

#include <map>
#include <vector>

// Sans broche d'interruption : INT_EXPANDER (PB0) partage la ligne EXTI 0 avec MENU_BUTTON (PA0).
SteamiMCP23009E expander(Steami.wire(), RST_EXPANDER, MCP23009_I2C_ADDR);

static const std::map<uint8_t, String> kButtons = {
  {MCP23009_BTN_UP, "HAUT"},
  {MCP23009_BTN_DOWN, "BAS"},
  {MCP23009_BTN_LEFT, "GAUCHE"},
  {MCP23009_BTN_RIGHT, "DROITE"},
};

void wait_all_released() {
  while (true) {
    bool released = true;
    for (const auto& [pinNumber, name] : kButtons) {
      if (expander.getLevel(pinNumber) == MCP23009_LOGIC_LOW) {
        released = false;
        break;
      }
    }
    if (released) {
      break;
    }
    delay(20);
  }
}

String wait_for_button() {
  wait_all_released();
  while (true) {
    for (const auto& [pinNumber, name] : kButtons) {
      if (expander.getLevel(pinNumber) == MCP23009_LOGIC_LOW) {
        while (expander.getLevel(pinNumber) == MCP23009_LOGIC_LOW) {
          delay(20);
        }
        return name;
      }
    }
    delay(20);
  }
}

void showDirection(const String& name) {
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_BLUE, LOW);

  if (name == "HAUT") {
    digitalWrite(LED_RED, HIGH);
  } else if (name == "BAS") {
    digitalWrite(LED_GREEN, HIGH);
  } else if (name == "DROITE") {
    digitalWrite(LED_BLUE, HIGH);
  } else if (name == "GAUCHE") {
    digitalWrite(LED_RED, HIGH);
    digitalWrite(LED_GREEN, HIGH);
    digitalWrite(LED_BLUE, HIGH);
  }

  delay(500);
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_BLUE, LOW);
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
  }

  expander.begin();

  for (const auto& [pinNumber, name] : kButtons) {
    expander.setup(pinNumber, MCP23009_DIR_INPUT, MCP23009_PULLUP);
  }

  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);

  randomSeed(analogRead(0));

  Serial.println("Simon : regarder la suite de LED, puis la répéter sur le D-PAD.");
}

void loop() {
  int score = 0;
  std::vector<String> sequence;

  while (true) {
    auto it = kButtons.begin();
    std::advance(it, random(kButtons.size()));
    String nextName = it->second;
    sequence.push_back(nextName);

    for (const auto& name : sequence) {
      showDirection(name);
      delay(200);
    }

    bool success = true;
    for (const auto& expected : sequence) {
      String received = wait_for_button();
      showDirection(received);
      if (received != expected) {
        success = false;
        break;
      }
    }

    if (!success) {
      Serial.println("Perdu ! Score final :");
      Serial.println(score);
      sequence.clear();
      score = 0;
    } else {
      score++;
      Serial.println("Bravo ! Score actuel :");
      Serial.println(score);
    }
    delay(800);
  }
}
