// Décodeur Morse : saisir du code Morse avec la flèche HAUT du D-PAD.
// Un appui court sur HAUT (< 300 ms) saisit un point.
// Un appui long sur HAUT (>= 300 ms) saisit un trait.
// Appuyer sur BAS décode la suite saisie ; le résultat s'écrit sur le moniteur
// série (115200 bauds).
//
// Les flèches du D-PAD sont des entrées de l'extenseur MCP23009E, sur le bus
// I2C interne de la carte (Steami.wire()). Aucun branchement externe.
// Reprend l'exemple MorseCode de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiMCP23009E.h>

#include <map>

constexpr uint32_t kDotThresholdMs = 300;
constexpr uint32_t kDebounceDelayMs = 50;

static const std::map<String, char> kMorseTable = {
  {".-", 'A'},   {"-...", 'B'}, {"-.-.", 'C'}, {"-..", 'D'},  {".", 'E'},    {"..-.", 'F'},
  {"--.", 'G'},  {"....", 'H'}, {"..", 'I'},   {".---", 'J'}, {"-.-", 'K'},  {".-..", 'L'},
  {"--", 'M'},   {"-.", 'N'},   {"---", 'O'},  {".--.", 'P'}, {"--.-", 'Q'}, {".-.", 'R'},
  {"...", 'S'},  {"-", 'T'},    {"..-", 'U'},  {"...-", 'V'}, {".--", 'W'},  {"-..-", 'X'},
  {"-.--", 'Y'}, {"--..", 'Z'},
};

String code = "";

bool upWasPressed = false;
uint32_t upPressStart = 0;

// Sans broche d'interruption : INT_EXPANDER (PB0) partage la ligne EXTI 0 avec MENU_BUTTON (PA0).
SteamiMCP23009E expander(Steami.wire(), RST_EXPANDER, MCP23009_I2C_ADDR);

void decodeMorse() {
  if (code == "") {
    Serial.println("Aucun code Morse à décoder.");
    return;
  }

  auto it = kMorseTable.find(code);
  if (it != kMorseTable.end()) {
    Serial.print("Décodé : ");
    Serial.println(it->second);
  } else {
    Serial.print("Code inconnu : ");
    Serial.println(code);
  }

  code = "";
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attend jusqu'à 2 s le moniteur série.
  }

  expander.begin();

  expander.setup(MCP23009_BTN_UP, MCP23009_DIR_INPUT, MCP23009_PULLUP);
  expander.setup(MCP23009_BTN_DOWN, MCP23009_DIR_INPUT, MCP23009_PULLUP);

  Serial.println("Décodeur Morse");
  Serial.println("HAUT appui court : point");
  Serial.println("HAUT appui long : trait");
  Serial.println("BAS : décoder le code saisi");
}

void loop() {
  bool upPressed = expander.getLevel(MCP23009_BTN_UP) == MCP23009_LOGIC_LOW;
  bool downPressed = expander.getLevel(MCP23009_BTN_DOWN) == MCP23009_LOGIC_LOW;

  if (upPressed && !upWasPressed) {
    upPressStart = millis();
    upWasPressed = true;
  }

  if (!upPressed && upWasPressed) {
    uint32_t pressDuration = millis() - upPressStart;

    if (pressDuration < kDotThresholdMs) {
      code += ".";
      Serial.println("Point");
    } else {
      code += "-";
      Serial.println("Trait");
    }

    Serial.print("Code actuel : ");
    Serial.println(code);

    upWasPressed = false;
    delay(kDebounceDelayMs);
  }

  if (downPressed) {
    decodeMorse();

    while (expander.getLevel(MCP23009_BTN_DOWN) == MCP23009_LOGIC_LOW) {
      delay(10);
    }

    delay(kDebounceDelayMs);
  }
}
