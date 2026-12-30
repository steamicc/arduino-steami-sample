// Station de pression : lit la pression et la température toutes les 5 s, les écrit sur le
// moniteur série et les ajoute à un fichier CSV du disque USB de la STeaMi.
//
// La puce DAPLink garde un seul fichier utilisateur dans sa flash externe. Le croquis le nomme
// WSTATION.CSV, l'efface, écrit la ligne d'en-tête, puis ajoute une ligne par mesure (température
// en °C, pression en hPa) :
//
//     temperature;pression
//     22.4;1013.2
//
// ATTENTION : avec ERASE_ON_START à true (la valeur par défaut), chaque démarrage efface le
// fichier utilisateur, quel que soit son nom : le copier d'abord depuis le disque USB STeaMi s'il
// compte. Mettre ERASE_ON_START à false pour ajouter à la suite du fichier (l'en-tête n'est alors
// écrit que si le fichier est vide).
//
// Débrancher puis rebrancher la carte pour voir les nouvelles lignes de WSTATION.CSV sur le disque
// USB STeaMi. Chaque mesure est aussi écrite sur le moniteur série (115200 bauds).
//
// Le WSEN-PADS (V1a et V1b ; la V1c a un BME280 à la place) et la puce DAPLink sont tous deux sur
// le bus I2C interne de la STeaMi ; les pilotes utilisent le bus de la carte, Steami.wire().
// Reprend l'exemple weather_station de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiDaplinkBridge.h>
#include <SteamiDaplinkFlash.h>
#include <SteamiWsenPads.h>

SteamiWsenPads sensor(Steami.wire());       // le bus I2C interne de la carte
SteamiDaplinkBridge bridge(Steami.wire());  // même bus
SteamiDaplinkFlash flash(bridge);

constexpr uint32_t LOG_PERIOD_MS = 5000;
constexpr bool ERASE_ON_START = true;

// Écrit un message et s'arrête : la station ne peut pas marcher sans le capteur ni la flash.
void halt(const char* message) {
  Serial.println(message);
  while (true) {
    delay(1000);
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attend jusqu'à 2 s que le CDC USB de l'hôte soit énuméré, pour que les
    // diagnostics ci-dessous ne soient pas perdus sans bruit.
  }

  if (!sensor.begin()) {
    halt("WSEN-PADS non détecté : vérifier le câblage.");
  }
  if (!flash.begin()) {
    halt("Pont DAPLink introuvable.");
  }

  sensor.setContinuous(ODR_10_HZ);

  // Nomme le fichier et l'efface
  if (!flash.setFilename("WSTATION", "CSV")) {
    halt("Nommage du fichier impossible.");
  }
  if (ERASE_ON_START) {
    if (!flash.clearFlash()) {
      halt("Effacement du fichier impossible.");
    }
    Serial.println("Flash effacée.");
  }

  // Le fichier s'arrête à son premier octet 0xFF : lire un octet suffit pour savoir
  // s'il est vide et s'il lui faut l'en-tête CSV.
  uint8_t first;
  if (flash.read(&first, 1) == 0) {
    flash.writeLine("temperature;pression");
  }

  // Laisse finir la première conversion : les registres de données sont vides avant.
  while (!sensor.dataReady()) {
    delay(10);
  }
}

void loop() {
  float pressure = sensor.pressureHpa();
  float temperature = sensor.temperature();

  Serial.print("P : ");
  Serial.print(pressure, 2);
  Serial.print(" hPa  T : ");
  Serial.print(temperature, 2);
  Serial.println(" °C");

  // Avec la bibliothèque C par défaut (Newlib Nano), snprintf() n'écrit pas les
  // flottants : dtostrf() les met en forme.
  char temperatureText[12];
  char pressureText[12];
  dtostrf(temperature, 1, 1, temperatureText);
  dtostrf(pressure, 1, 1, pressureText);
  char line[32];
  snprintf(line, sizeof(line), "%s;%s", temperatureText, pressureText);

  // Le DAPLink fait aussi passer la console, et peut perdre des caractères pendant une
  // écriture du fichier : attendre la fin de l'envoi.
  Serial.flush();
  if (flash.writeLine(line) != strlen(line) + 1) {
    Serial.println("Écriture impossible (flash pleine ?).");
  }

  delay(LOG_PERIOD_MS);
}
