// BLE ÉMETTRE : chaque carte annonce sa distance mesurée et affiche celles des
// autres cartes STeaMi proches ; MENU revient au menu BLE (advertizing.py).
//
// Format sur l'air, le même que l'original pour qu'une carte Arduino et une
// carte MicroPython se comprennent : une annonce non connectable avec le nom
// complet « STeaMi-XXXX » (XXXX : les 2 derniers octets de l'adresse BLE) et
// une donnée fabricant de 2 octets, la distance en mm en entier signé de
// 16 bits petit-boutiste, sans identifiant de société. STM32duinoBLE ajoute
// les drapeaux (3 octets) en tête de l'annonce.
//
// Les quatre tâches d'asyncio (capteur, BLE, affichage, bouton) deviennent une
// boucle rythmée par millis() : recherche 200 ms, pause 250 ms, annonce
// 200 ms, pause 200 ms, et ainsi de suite ; distance relevée toutes les
// secondes ; écran redessiné toutes les 200 ms.
//
// Corrections : l'original écrivait « cm » sur le port série alors que la
// distance est en mm. La liste des cartes vues est limitée à MAX_DEVICES (la
// plus ancienne laisse sa place) ; comme dans l'original, une carte n'en est
// jamais retirée et l'écran montre les 4 vues le plus récemment.

#include "demo.h"

#include <STM32duinoBLE.h>

// === Paramètres du BLE ===
static const uint32_t SCAN_DURATION = 200;  // durée de la recherche en ms
static const uint32_t ADV_TIMEOUT = 200;    // durée de l'annonce en ms
static const uint16_t ADV_INTERVAL = 240;   // 150 ms, en pas de 0,625 ms
static const int MAX_DEVICES = 8;

// === Données locales et des autres appareils ===
static char deviceName[16] = "STeaMi-0000";
static int16_t localDistance = 0;

struct Device {
  bool used;
  char name[30];
  int16_t distance;
  uint32_t lastSeen;
};
static Device devicesDistances[MAX_DEVICES];

static BLEAdvertisingData advData;
static uint8_t manData[2];

void advBegin() {
  // Suffixe du nom : les 2 derniers octets de l'adresse « aa:bb:cc:dd:ee:ff ».
  if (bleReady) {
    String address = BLE.address();
    address.toUpperCase();
    if (address.length() == 17) {
      snprintf(deviceName, sizeof deviceName, "STeaMi-%s%s", address.substring(12, 14).c_str(),
               address.substring(15, 17).c_str());
    }
  }
  Serial.print("Nom de la carte : ");
  Serial.println(deviceName);
}

// === Fonctions auxiliaires ===
static int textXCenter(const char* text) {
  // Cellules de 8 px de large sur les deux écrans
  return max((screen.width() - screen.textWidth(text)) / 2, 0);
}

static void textAt(const char* text, int x, int y) {
  // y en pixels réels : police 8x8 sur 128 px, Spleen 8x16 sur 240 px
  screen.text(text, x, y, STEAMI_WHITE);
}

static void noteDevice(const char* name, int16_t distance) {
  int slot = -1;
  int oldest = 0;
  for (int i = 0; i < MAX_DEVICES; i++) {
    if (devicesDistances[i].used && strcmp(devicesDistances[i].name, name) == 0) {
      slot = i;
      break;
    }
    if (!devicesDistances[i].used && slot < 0) slot = i;
    if (devicesDistances[i].lastSeen < devicesDistances[oldest].lastSeen) oldest = i;
  }
  if (slot < 0) slot = oldest;
  Device& d = devicesDistances[slot];
  d.used = true;
  strncpy(d.name, name, sizeof d.name - 1);
  d.name[sizeof d.name - 1] = '\0';
  d.distance = distance;
  d.lastSeen = millis();
}

// === Étapes de la boucle ===
static void readScan() {
  for (BLEDevice device = BLE.available(); device; device = BLE.available()) {
    String name = device.localName();
    if (!name.startsWith("STeaMi") || name == deviceName) continue;
    uint8_t data[2];
    if (device.manufacturerDataLength() != 2 || device.manufacturerData(data, 2) != 2) continue;
    int16_t distance = (int16_t)(data[0] | (data[1] << 8));
    noteDevice(name.c_str(), distance);
    Serial.print("Reçu de ");
    Serial.print(name);
    Serial.print(" : ");
    Serial.print(distance);
    Serial.println(" mm");
  }
}

static void startAdvertising() {
  manData[0] = (uint8_t)(localDistance & 0xFF);
  manData[1] = (uint8_t)((uint16_t)localDistance >> 8);
  advData.setLocalName(deviceName);  // dans l'annonce, pas dans la réponse de scan
  advData.setManufacturerData(manData, sizeof manData);
  BLE.setAdvertisingData(advData);
  BLE.setConnectable(false);
  BLE.setAdvertisingInterval(ADV_INTERVAL);
  BLE.advertise();
}

static void displayDevices() {
  char line[40];
  screen.clear();
  screen.title(deviceName, STEAMI_WHITE);
  snprintf(line, sizeof line, "Moi : %d", localDistance);
  textAt(line, textXCenter("Moi : XXX"), u(32));

  // Les 4 appareils vus le plus récemment, du plus récent au plus ancien.
  // Une ligne toutes les hauteurs de cellule + 2k px (10 sur 128 px, 20 sur
  // 240 px).
  bool shown[MAX_DEVICES] = {};
  int step = screen.textHeight() + 2 * k();
  int y = u(50);
  for (int n = 0; n < 4; n++) {
    int best = -1;
    for (int i = 0; i < MAX_DEVICES; i++) {
      if (!devicesDistances[i].used || shown[i]) continue;
      if (best < 0 || devicesDistances[i].lastSeen > devicesDistances[best].lastSeen) best = i;
    }
    if (best < 0) break;
    shown[best] = true;
    const Device& d = devicesDistances[best];
    size_t len = strlen(d.name);
    const char* suffix = len > 4 ? d.name + len - 4 : d.name;
    snprintf(line, sizeof line, "%s: %d", suffix, d.distance);
    textAt(line, textXCenter("XXXX: XXX"), y);
    y += step;
  }
  screen.show();
}

enum class Phase : uint8_t { SCAN, AFTER_SCAN, ADVERTISE, AFTER_ADVERTISE };

void runBleAdv() {
  Phase phase = Phase::SCAN;
  uint32_t phaseStart = millis();
  uint32_t lastSensor = 0;
  uint32_t lastDisplay = 0;
  bool firstPass = true;

  Serial.println("Tâche BLE : début du scan...");
  if (bleReady) BLE.scan(true);  // avec les doublons : chaque nouvelle distance arrive
  Serial.println("Tâche BLE : scan en cours...");

  for (;;) {
    uint32_t now = millis();

    // Bouton : MENU arrête tout
    if (buttons.wasPressed(SteamiButton::MENU)) {
      Serial.println("Bouton MENU appuyé. Annulation des tâches...");
      if (bleReady) {
        BLE.stopScan();
        BLE.stopAdvertise();
      }
      Serial.println("Tâche capteur annulée.");
      Serial.println("Tâche BLE annulée.");
      Serial.println("Tâche affichage annulée.");
      return;
    }

    // Capteur : une mesure par seconde
    if (firstPass || now - lastSensor >= 1000) {
      lastSensor = now;
      localDistance = (int16_t)distance.read();
    }

    // BLE : recherche, pause, annonce, pause
    if (bleReady) {
      switch (phase) {
        case Phase::SCAN:
          readScan();
          if (now - phaseStart >= SCAN_DURATION) {
            BLE.stopScan();
            phase = Phase::AFTER_SCAN;
            phaseStart = now;
          }
          break;
        case Phase::AFTER_SCAN:
          if (now - phaseStart >= SCAN_DURATION + 50) {
            Serial.println("Tâche BLE : annonce en cours...");
            startAdvertising();
            phase = Phase::ADVERTISE;
            phaseStart = now;
          }
          break;
        case Phase::ADVERTISE:
          if (now - phaseStart >= ADV_TIMEOUT) {
            BLE.stopAdvertise();
            Serial.println("Annonce expirée.");
            phase = Phase::AFTER_ADVERTISE;
            phaseStart = now;
          }
          break;
        case Phase::AFTER_ADVERTISE:
          if (now - phaseStart >= 200) {
            Serial.println("Tâche BLE : début du scan...");
            BLE.scan(true);
            Serial.println("Tâche BLE : scan en cours...");
            phase = Phase::SCAN;
            phaseStart = now;
          }
          break;
      }
    }

    // Affichage : toutes les 200 ms
    if (firstPass || now - lastDisplay >= 200) {
      lastDisplay = now;
      displayDevices();
    }
    firstPass = false;
  }
}
