// Cadenas à code sur le D-PAD : saisir la suite HAUT HAUT BAS GAUCHE DROITE
// pour le déverrouiller. Chaque flèche compte quand elle est relâchée, et le
// moniteur série (115200 bauds) affiche la saisie en cours. Une mauvaise
// flèche écrit ERREUR et la saisie recommence ; la suite complète écrit
// DÉVERROUILLÉ, puis le cadenas attend un nouvel essai.
//
// Les quatre flèches du D-PAD sont des entrées de l'extenseur MCP23009E, sur
// le bus I2C interne de la carte (Steami.wire()). Aucun branchement externe.
// Reprend l'exemple CombinationLock de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiMCP23009E.h>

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

static const char* const kSecret[] = {"HAUT", "HAUT", "BAS", "GAUCHE", "DROITE"};
static const size_t kSecretLength = sizeof(kSecret) / sizeof(kSecret[0]);

// Les flèches saisies jusqu'ici ; un essai ne dépasse jamais la longueur du secret.
const char* entered[kSecretLength];
size_t enteredCount = 0;

void wait_all_released() {
  while (true) {
    bool released = true;
    for (const auto& button : kButtons) {
      if (expander.getLevel(button.pin) != MCP23009_LOGIC_HIGH) {
        released = false;
        break;
      }
    }
    if (released) {
      return;
    }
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

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
  }

  expander.begin();

  for (const auto& button : kButtons) {
    expander.setup(button.pin, MCP23009_DIR_INPUT, MCP23009_PULLUP);
  }

  Serial.println("=================================");
  Serial.println("Cadenas à code");
  Serial.println("=================================");
  Serial.println();
  Serial.println("Saisir la suite secrète sur le D-PAD.");
  Serial.println();
}

void loop() {
  const char* button = wait_for_button();
  entered[enteredCount++] = button;

  Serial.print("Saisie : ");
  for (size_t i = 0; i < enteredCount; i++) {
    if (i > 0) {
      Serial.print("-");
    }
    Serial.print(entered[i]);
  }
  Serial.println();

  // Les noms viennent de kButtons et kSecret : comparer le texte, pas les pointeurs.
  if (strcmp(button, kSecret[enteredCount - 1]) != 0) {
    Serial.println("ERREUR");
    enteredCount = 0;
    Serial.println();
    return;
  }

  if (enteredCount == kSecretLength) {
    Serial.println("DÉVERROUILLÉ");
    enteredCount = 0;
    Serial.println();
  }
}
