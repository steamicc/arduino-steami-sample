// Piano sur le D-PAD : chaque flèche joue une note sur le buzzer de la carte.
//
//   HAUT    -> do
//   DROITE  -> ré
//   BAS     -> mi
//   GAUCHE  -> fa
//
// Une note dure tant que sa flèche est tenue. Avec deux flèches tenues ou plus,
// la note de la première de la liste ci-dessus passe à l'octave supérieure. Le
// moniteur série (115200 bauds) affiche chaque nouvelle note. MENU arrête le
// piano : le buzzer se tait et le croquis ne fait plus rien jusqu'au prochain
// redémarrage.
//
// Les quatre flèches du D-PAD sont des entrées de l'extenseur MCP23009E, sur
// le bus I2C interne de la carte (Steami.wire()). MENU_BUTTON et SPEAKER sont
// des broches du STM32 exportées par la variante STeaMi. Aucun branchement
// externe.
// Reprend l'exemple DpadPiano de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiMCP23009E.h>

// Sans broche d'interruption : INT_EXPANDER (PB0) partage la ligne EXTI 0 avec MENU_BUTTON (PA0).
SteamiMCP23009E expander(Steami.wire(), RST_EXPANDER, MCP23009_I2C_ADDR);

struct PianoKey {
  uint8_t pin;
  const char* name;
  unsigned int lowHz;   // do4, ré4, mi4, fa4
  unsigned int highHz;  // do5, ré5, mi5, fa5
};

static const PianoKey kKeys[] = {
  {MCP23009_BTN_UP, "HAUT", 262, 523},
  {MCP23009_BTN_RIGHT, "DROITE", 294, 587},
  {MCP23009_BTN_DOWN, "BAS", 330, 659},
  {MCP23009_BTN_LEFT, "GAUCHE", 349, 698},
};

const PianoKey* lastKey = nullptr;
bool lastHigh = false;
unsigned int lastFrequency = 0;
bool running = true;

void wait_menu_release() {
  while (digitalRead(MENU_BUTTON) == LOW) {
    delay(20);
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
  }

  pinMode(MENU_BUTTON, INPUT_PULLUP);

  expander.begin();

  for (const auto& key : kKeys) {
    expander.setup(key.pin, MCP23009_DIR_INPUT, MCP23009_PULLUP);
  }

  Serial.println("=================================");
  Serial.println("Piano du D-PAD");
  Serial.println("=================================");
  Serial.println();
  Serial.println("HAUT    -> do");
  Serial.println("DROITE  -> ré");
  Serial.println("BAS     -> mi");
  Serial.println("GAUCHE  -> fa");
  Serial.println("Deux flèches ou plus -> octave supérieure");
  Serial.println("MENU    -> quitter");
  Serial.println();
}

void loop() {
  if (!running) {
    return;
  }

  if (digitalRead(MENU_BUTTON) == LOW) {
    Serial.println("Bouton MENU appuyé, arrêt du piano.");
    wait_menu_release();
    noTone(SPEAKER);
    running = false;
    return;
  }

  // La première flèche tenue donne la note ; une deuxième monte d'une octave.
  const PianoKey* key = nullptr;
  uint8_t pressedCount = 0;
  for (const auto& candidate : kKeys) {
    if (expander.getLevel(candidate.pin) == MCP23009_LOGIC_LOW) {
      if (key == nullptr) {
        key = &candidate;
      }
      pressedCount++;
    }
  }

  if (key == nullptr) {
    if (lastFrequency != 0) {
      noTone(SPEAKER);
    }
    lastKey = nullptr;
    lastHigh = false;
    lastFrequency = 0;
    delay(20);
    return;
  }

  bool high = pressedCount >= 2;
  unsigned int frequency = high ? key->highHz : key->lowHz;

  if (key != lastKey || high != lastHigh) {
    Serial.print("Note : ");
    Serial.print(key->name);
    Serial.print(" - ");
    Serial.print(frequency);
    Serial.print(" Hz (octave ");
    Serial.print(high ? "haute" : "basse");
    Serial.println(")");
    tone(SPEAKER, frequency);
    lastKey = key;
    lastHigh = high;
    lastFrequency = frequency;
  }

  delay(20);
}
