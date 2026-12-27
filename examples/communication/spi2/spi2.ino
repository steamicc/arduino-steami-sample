// Croquis de la page du wiki « Bus SPI (docs/software/arduino/explorer/broches/spi.md) ».

// Vérifie le bus SPI externe (SPI2) sans module : relier P14 (MISO) à P15
// (MOSI) par un fil. Chaque octet envoyé revient alors sur MISO. Un échange
// toutes les 2 secondes.

#include <SPI.h>

const uint8_t ENVOI[] = {'S', 'T', 'e', 'a', 'M', 'i'};
const size_t TAILLE = sizeof(ENVOI);

void afficher(const char* titre, const uint8_t* octets) {
  Serial.print(titre);
  for (size_t i = 0; i < TAILLE; i++) {
    // Un octet qui n'est pas une lettre s'affiche « . »
    Serial.print(isPrintable(octets[i]) ? (char)octets[i] : '.');
  }
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  pinMode(P16, OUTPUT);  // CS, active à l'état bas
  digitalWrite(P16, HIGH);
  SPI.begin();  // SPI est le bus externe SPI2 : P13 (SCK), P14 (MISO), P15 (MOSI)
}

void loop() {
  uint8_t recu[TAILLE];
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(P16, LOW);
  SPI.transfer(ENVOI, recu, TAILLE);  // envoie et reçoit en même temps
  digitalWrite(P16, HIGH);
  SPI.endTransaction();

  afficher("Envoyé : ", ENVOI);
  afficher("Reçu   : ", recu);  // le même texte si P14 est relié à P15
  delay(2000);
}
