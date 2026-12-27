// Croquis de la page du wiki « Bluetooth LE avancé (docs/software/arduino/explorer/radio/ble-avance.md) ».

// Cherche les appareils Bluetooth voisins pendant 5 secondes, puis les affiche
// du signal le plus fort au plus faible (RSSI, en dBm), avec leur adresse et
// leur nom. La recherche recommence toutes les 10 secondes.

#include <STM32duinoBLE.h>

const unsigned long DUREE_MS = 5000;
const int MAX_APPAREILS = 32;  // les suivants sont ignorés

struct Appareil {
  char adresse[18];  // aa:bb:cc:dd:ee:ff
  char nom[21];      // vide si l'appareil n'annonce pas de nom
  int rssi;
};

Appareil appareils[MAX_APPAREILS];
int nombre = 0;

// Ajoute l'appareil au tableau, ou met à jour son nom et son RSSI
void noter(BLEDevice& appareil) {
  char adresse[18];
  appareil.address().toCharArray(adresse, sizeof(adresse));

  int i = 0;
  while (i < nombre && strcmp(appareils[i].adresse, adresse) != 0) {
    i++;
  }
  if (i == nombre) {
    if (nombre == MAX_APPAREILS) {
      return;
    }
    nombre++;
    strcpy(appareils[i].adresse, adresse);
    appareils[i].nom[0] = '\0';
  }
  // Le nom arrive souvent dans la réponse de scan, pas dans l'annonce
  if (appareil.hasLocalName()) {
    appareil.localName().toCharArray(appareils[i].nom, sizeof(appareils[i].nom));
  }
  appareils[i].rssi = appareil.rssi();
}

// Tri par insertion, du signal le plus fort au plus faible
void trier() {
  for (int i = 1; i < nombre; i++) {
    Appareil courant = appareils[i];
    int j = i - 1;
    while (j >= 0 && appareils[j].rssi < courant.rssi) {
      appareils[j + 1] = appareils[j];
      j--;
    }
    appareils[j + 1] = courant;
  }
}

void setup() {
  Serial.begin(115200);
  if (!BLE.begin()) {
    Serial.println("Bluetooth indisponible : vérifier la pile radio");
    while (true) {
    }
  }
}

void loop() {
  Serial.println("Recherche pendant 5 secondes...");
  nombre = 0;
  BLE.scan(true);  // true : chaque annonce reçue est remontée, pas seulement la première
  unsigned long debut = millis();
  while (millis() - debut < DUREE_MS) {
    BLEDevice appareil = BLE.available();
    if (appareil) {
      noter(appareil);
    }
  }
  BLE.stopScan();

  trier();
  for (int i = 0; i < nombre; i++) {
    Serial.print(appareils[i].adresse);
    Serial.print(" ");
    Serial.print(appareils[i].rssi);
    Serial.print(" dBm ");
    Serial.println(appareils[i].nom[0] != '\0' ? appareils[i].nom : "?");
  }
  Serial.print(nombre);
  Serial.println(" appareils trouvés");
  Serial.println();
  delay(10000);
}
