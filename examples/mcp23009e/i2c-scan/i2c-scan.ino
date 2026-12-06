// Scan des deux bus I2C de la carte STeaMi pour trouver le MCP23009E et les
// autres puces qui répondent.
//
// Le croquis réinitialise d'abord l'extenseur (RST_EXPANDER à l'état BAS
// pendant une seconde), puis sonde chaque adresse sur 7 bits de 0x08 à 0x77 sur :
//   - le bus interne, Steami.wire() (SDA PB9, SCL PB8), où se trouvent le
//     MCP23009E et les autres puces de la carte ;
//   - le bus externe, Wire (SDA PC1, SCL PC0), les broches I2C du connecteur
//     de bord.
// Chaque adresse qui répond est écrite en hexadécimal et en décimal sur le
// moniteur série (115200 bauds). 0x20, MCP23009_I2C_ADDR, est signalée comme
// l'adresse par défaut du MCP23009E, et le reste de 0x20-0x27 comme un MCP23xxx
// possible. Aucun branchement externe.
// Reprend l'exemple I2cScan de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiMCP23009E.h>
#include <Wire.h>

struct I2cBus {
  const char* name;
  const char* pins;
  TwoWire* wire;
};

void printRule() {
  for (uint8_t i = 0; i < 60; i++) {
    Serial.print('=');
  }
  Serial.println();
}

void printHex(uint8_t value) {
  Serial.print("0x");
  if (value < 0x10) {
    Serial.print('0');
  }
  Serial.print(value, HEX);
}

void scanBus(const I2cBus& bus) {
  Serial.print("Scan du bus I2C ");
  Serial.print(bus.name);
  Serial.println("...");
  Serial.print("  Configuration : ");
  Serial.println(bus.pins);

  uint8_t found[0x78];
  uint8_t count = 0;
  for (uint8_t address = 0x08; address <= 0x77; address++) {
    bus.wire->beginTransmission(address);
    if (bus.wire->endTransmission() == 0) {
      found[count++] = address;
    }
  }

  if (count == 0) {
    Serial.print("  ✗ Aucun périphérique sur le bus ");
    Serial.println(bus.name);
    Serial.println();
    return;
  }

  Serial.print("  ✓ ");
  Serial.print(count);
  Serial.println(" périphérique(s) trouvé(s) :");
  for (uint8_t i = 0; i < count; i++) {
    uint8_t address = found[i];
    Serial.print("    - ");
    printHex(address);
    Serial.print(" (décimal : ");
    Serial.print(address);
    Serial.println(")");

    if (address == MCP23009_I2C_ADDR) {
      Serial.println("      → Peut être le MCP23009E (adresse par défaut)");
    } else if (address >= 0x20 && address <= 0x27) {
      Serial.println("      → Peut être un MCP23xxx");
    }
  }
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
  }

  // Maintient l'extenseur en réinitialisation pendant une seconde, puis le relâche.
  pinMode(RST_EXPANDER, OUTPUT);
  digitalWrite(RST_EXPANDER, LOW);
  delay(1000);
  digitalWrite(RST_EXPANDER, HIGH);

  printRule();
  Serial.println("Scanner I2C : recherche de périphériques");
  printRule();
  Serial.println();

  Wire.begin();
  const I2cBus buses[] = {
    {"interne", "SDA=PB9 SCL=PB8", &Steami.wire()},
    {"externe", "SDA=PC1 SCL=PC0", &Wire},
  };
  for (const auto& bus : buses) {
    scanBus(bus);
  }

  printRule();
  Serial.println("Scan terminé !");
  Serial.println();
  Serial.println("Remarques :");
  Serial.println("  - L'adresse par défaut du MCP23009E est 0x20 (décimal 32)");
  Serial.println("  - Les puces MCP23xxx standard utilisent 0x20-0x27");
  Serial.println("  - Vérifier l'adresse sur le schéma de la carte");
  printRule();
}

void loop() {}
