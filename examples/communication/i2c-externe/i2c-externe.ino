// Croquis de la page du wiki « Bus I2C (docs/software/arduino/explorer/broches/i2c/index.md) ».

// Cherche les modules branchés sur le bus I2C externe (I2C3) : connecteurs
// STEMMA QT/Qwiic et broches P19 (SCL) et P20 (SDA). Recommence toutes les
// 2 secondes.

#include <Wire.h>

void setup() {
  Serial.begin(115200);
  Wire.begin();  // Wire est le bus externe I2C3
}

void loop() {
  Serial.print("Modules :");
  // De 0x08 à 0x77 : les autres adresses sont réservées par la norme I2C.
  for (uint8_t adresse = 0x08; adresse <= 0x77; adresse++) {
    Wire.beginTransmission(adresse);
    if (Wire.endTransmission() == 0) {  // 0 : le module a répondu
      char texte[6];
      snprintf(texte, sizeof(texte), " 0x%02x", adresse);
      Serial.print(texte);
    }
  }
  Serial.println();
  delay(2000);
}
