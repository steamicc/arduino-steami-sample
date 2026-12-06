// Jauge de batterie : le journal de la batterie dans le fichier du disque USB.
//
// Une ligne par minute dans un fichier CSV du disque USB de la carte, pour
// tracer la durée d'une charge. Chaque ligne donne les secondes depuis le
// démarrage, la tension (mV), la charge (%), le courant moyen (mA, négatif
// quand la batterie se décharge) et la capacité restante (mAh) :
//
//     seconds,voltage_mv,charge_percent,current_ma,remaining_mah
//     0,3987,82,-48,512
//     60,3984,82,-47,511
//
// ATTENTION : ce croquis écrit dans la flash externe de la puce DAPLink (le
// fichier utilisateur du disque USB de la carte). Avec ERASE_ON_START à true,
// il efface d'abord ce fichier.
//
// Faire tourner la carte sur sa batterie, USB débranché, pendant la durée du
// test. Pour lire le fichier, débrancher aussi la batterie : elle garde la puce
// DAPLink alimentée, et le disque STeaMi liste le fichier tel qu'il était au
// démarrage de cette puce. Brancher ensuite le câble USB et ouvrir BATTERY.CSV
// sur le disque (sans batterie, la jauge ne répond pas : le croquis s'arrête
// avant d'ajouter quoi que ce soit). Chaque ligne s'écrit aussi sur le
// moniteur série (115200 bauds) tant que l'USB est branché.
//
// La puce DAPLink ne garde qu'un fichier : un nouveau lancement y ajoute des
// lignes, et les secondes repartent de 0. Mettre ERASE_ON_START à true pour
// repartir d'un fichier vide (effacer une flash pleine prend environ 20 s).
//
// La jauge BQ27441 et la puce DAPLink sont sur le bus I2C interne de la carte ;
// les pilotes utilisent ce bus, Steami.wire(). Une batterie branchée est
// nécessaire. Aucun branchement externe.
// Reprend l'exemple battery_logger de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBQ27441.h>
#include <SteamiBoard.h>
#include <SteamiDaplinkBridge.h>
#include <SteamiDaplinkFlash.h>

SteamiBQ27441 fuelGauge(Steami.wire());     // le bus I2C interne de la carte
SteamiDaplinkBridge bridge(Steami.wire());  // même bus
SteamiDaplinkFlash flash(bridge);

// Une ligne par minute : environ 25 octets, donc une journée prend environ
// 36 Ko des 8 Mo de la flash.
constexpr uint32_t LOG_PERIOD_MS = 60000;
constexpr bool ERASE_ON_START = false;

// Écrit un message et s'arrête : le journal ne peut pas marcher sans la jauge
// ou la flash.
void halt(const char* message) {
  Serial.println(message);
  while (true) {
    delay(1000);
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attendre jusqu'à 2 s que le port série USB soit prêt, pour ne pas perdre
    // les messages ci-dessous.
  }

  if (!fuelGauge.begin()) {
    halt("BQ27441 absent : vérifier le câblage.");
  }
  if (!flash.begin()) {
    halt("Pont DAPLink introuvable.");
  }

  if (ERASE_ON_START && !flash.clearFlash()) {
    halt("Effacement du fichier impossible.");
  }
  if (!flash.setFilename("BATTERY", "CSV")) {
    halt("Nommage du fichier impossible.");
  }

  // Le fichier finit à son premier octet 0xFF : lire un octet suffit pour savoir
  // s'il est vide et s'il lui faut l'en-tête CSV.
  uint8_t first;
  if (flash.read(&first, 1) == 0) {
    flash.writeLine("seconds,voltage_mv,charge_percent,current_ma,remaining_mah");
  }

  Serial.println("Journal dans BATTERY.CSV, une ligne par minute.");
}

void loop() {
  char line[64];
  snprintf(line, sizeof(line), "%lu,%u,%u,%d,%u", millis() / 1000UL,
           (unsigned)fuelGauge.voltageMv(), (unsigned)fuelGauge.stateOfCharge(),
           (int)fuelGauge.currentAverage(), (unsigned)fuelGauge.capacityRemaining());

  if (flash.writeLine(line) == strlen(line) + 1) {
    Serial.print("Enregistré : ");
    Serial.println(line);
  } else {
    Serial.println("Écriture impossible (flash pleine ?).");
  }

  delay(LOG_PERIOD_MS);
}
