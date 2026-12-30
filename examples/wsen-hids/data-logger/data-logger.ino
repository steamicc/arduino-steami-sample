// Journal d'humidité et de température : une mesure toutes les 5 secondes, écrite dans un
// fichier CSV du disque USB de la STeaMi et sur le moniteur série.
//
// Chaque ligne donne les secondes depuis le démarrage, l'humidité (%RH) et la température (C) :
//
//     secondes,humidite,temperature
//     0,45.12,23.48
//     5,45.20,23.47
//
// La puce DAPLink garde un seul fichier utilisateur dans sa flash externe : le croquis le nomme
// DATA.CSV et y ajoute des lignes, donc un nouveau lancement ajoute les siennes après les
// précédentes et les secondes repartent de 0. L'en-tête CSV n'est écrit dans le fichier que s'il
// est vide. Débrancher puis rebrancher la carte pour voir les nouvelles lignes de DATA.CSV sur le
// disque USB STeaMi.
//
// ATTENTION : avec ERASE_ON_START à true, toute la flash du DAPLink est effacée au démarrage
// (environ 20 s pour une flash pleine). Sauvegarder avant ce qu'il faut garder.
//
// Le WSEN-HIDS (V1a et V1b ; la V1c a un BME280 à la place) et la puce DAPLink sont tous deux sur
// le bus I2C interne de la STeaMi ; les pilotes utilisent le bus de la carte, Steami.wire().
// Téléverser puis ouvrir le moniteur série à 115200 bauds.
// Reprend l'exemple DataLogger de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiDaplinkBridge.h>
#include <SteamiDaplinkFlash.h>
#include <SteamiWsenHids.h>

SteamiWsenHids sensor(Steami.wire());       // le bus I2C interne de la carte
SteamiDaplinkBridge bridge(Steami.wire());  // même bus
SteamiDaplinkFlash flash(bridge);

constexpr uint32_t LOG_PERIOD_MS = 5000;
// Mettre à true pour effacer la flash du DAPLink au démarrage (DESTRUCTIF).
constexpr bool ERASE_ON_START = false;

constexpr const char* HEADER = "secondes,humidite,temperature";

uint32_t startMs = 0;

// Écrit un message et s'arrête : le journal ne peut pas marcher sans le capteur ni la flash.
void halt(const char* message) {
  Serial.println(message);
  while (true) {
    delay(1000);
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attend jusqu'à 2 s un moniteur connecté.
  }

  if (!sensor.begin()) {
    halt("WSEN-HIDS non détecté : vérifier le câblage et l'adresse I2C.");
  }
  if (!flash.begin()) {
    halt("Pont DAPLink introuvable.");
  }

  if (ERASE_ON_START) {
    if (!flash.clearFlash()) {
      halt("Effacement du fichier impossible.");
    }
    Serial.println("Flash effacée.");
  }
  if (!flash.setFilename("DATA", "CSV")) {
    halt("Nommage du fichier impossible.");
  }

  // Le fichier s'arrête à son premier octet 0xFF : lire un octet suffit pour savoir
  // s'il est vide et s'il lui faut l'en-tête CSV.
  uint8_t first;
  if (flash.read(&first, 1) == 0) {
    flash.writeLine(HEADER);
  }
  Serial.println(HEADER);

  startMs = millis();
}

void loop() {
  auto reading = sensor.readOneShot();
  unsigned long elapsedS = (millis() - startMs) / 1000UL;

  // Avec la bibliothèque C par défaut (Newlib Nano), snprintf() n'écrit pas les
  // flottants : dtostrf() les met en forme.
  char humidityText[12];
  char temperatureText[12];
  dtostrf(reading.humidity, 1, 2, humidityText);
  dtostrf(reading.temperature, 1, 2, temperatureText);
  char line[48];
  snprintf(line, sizeof(line), "%lu,%s,%s", elapsedS, humidityText, temperatureText);

  Serial.println(line);
  // Le DAPLink fait aussi passer la console, et peut perdre des caractères pendant une
  // écriture du fichier : attendre la fin de l'envoi.
  Serial.flush();
  if (flash.writeLine(line) != strlen(line) + 1) {
    Serial.println("Écriture impossible (flash pleine ?).");
  }

  delay(LOG_PERIOD_MS);
}
