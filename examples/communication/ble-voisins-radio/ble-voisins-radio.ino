// Voisins Bluetooth, version simplifiée : cherche les appareils Bluetooth
// voisins pendant 5 secondes, puis les affiche du signal le plus fort au plus
// faible (RSSI, en dBm), avec leur nom (leur adresse quand ils n'en annoncent
// pas), puis le nombre d'appareils trouvés. La recherche recommence toutes les
// 10 secondes.
//
// Version simplifiée de communication/ble-voisins, écrite avec SteamiRadio de
// la bibliothèque STeaMi : ble-voisins est la version complète, qui montre comment
// ça marche vraiment (STM32duinoBLE, table et tri écrits dans le croquis).
// Jumelle du programme MicroPython main-vittascience.py de
// communication/ble-voisins (micropython-steami-sample). Elle diffère de
// ble-voisins :
//   - un appareil nommé s'affiche sans son adresse, un appareil sans nom par son
//     adresse au lieu de « ? » ;
//   - la radio garde 16 appareils au plus (les appareils sans nom sortent les
//     premiers) au lieu de 32 : dans une salle pleine d'appareils, la liste est
//     plus courte.
//
// Matériel : aucun montage ; la pile radio BLE HCI Layer doit être installée sur
// la carte. Un RSSI proche de -40 dBm signale un appareil tout près ; vers
// -90 dBm, il est loin ou derrière un obstacle.

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint32_t DUREE_MS = 5000;

SteamiRadio radio;
String appareils[SteamiRadio::MAX_DEVICES];

void setup() {
  Serial.begin(115200);
  if (!radio.begin()) {
    Serial.println("Bluetooth indisponible : vérifier la pile radio");
    while (true) {
    }
  }
}

void loop() {
  Serial.println("Recherche pendant 5 secondes...");
  radio.scan(DUREE_MS);  // bloque pendant la recherche
  int nombre = radio.devices(appareils, SteamiRadio::MAX_DEVICES);  // signal le plus fort d'abord
  for (int i = 0; i < nombre; i++) {
    Serial.print(radio.rssi(appareils[i]));
    Serial.print(" dBm ");
    Serial.println(appareils[i]);
  }
  Serial.print(nombre);
  Serial.println(" appareils trouvés");
  Serial.println();
  delay(10000);  // rien n'écoute en attendant : delay() suffit
}
