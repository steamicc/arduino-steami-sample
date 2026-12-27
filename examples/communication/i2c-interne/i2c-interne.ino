// Croquis de la page du wiki « Bus I2C (docs/software/arduino/explorer/broches/i2c/index.md) ».

// Affiche la release de la carte, puis les adresses qui répondent sur le bus
// I2C interne (I2C1), toutes les 5 secondes.

#include <SteamiBoard.h>

void setup() {
  Serial.begin(115200);
  // L'expandeur MCP23009E (0x20) ne répond qu'une fois sorti de son reset
  pinMode(RST_EXPANDER, OUTPUT);
  digitalWrite(RST_EXPANDER, HIGH);
  delay(10);
}

void loop() {
  // La première détection écrit aussi une ligne [STeaMi] Board …
  const char* release = Steami.releaseName();  // V1c, ou V1a/V1b
  Serial.print("Carte : ");
  Serial.println(release);

  TwoWire& bus = Steami.wire();  // le bus I2C1, partagé avec les classes STeaMi
  Serial.print("Adresses :");
  // De 0x08 à 0x77 : les autres adresses sont réservées par la norme I2C.
  for (uint8_t adresse = 0x08; adresse <= 0x77; adresse++) {
    bus.beginTransmission(adresse);
    if (bus.endTransmission() == 0) {  // 0 : le composant a répondu
      char texte[6];
      snprintf(texte, sizeof(texte), " 0x%02x", adresse);
      Serial.print(texte);
    }
  }
  Serial.println();
  delay(5000);
}
