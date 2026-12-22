// Activité « Scénario 3 : périphérique P1 », portée du programme MicroPython
// activites/scenario-3-peripheral-1 (avec peripheral_base.py et mesh.py) :
// https://github.com/steamicc/micropython-steami-sample/blob/v1.0.0/examples/activites/scenario-3-peripheral-1/main.py
//
// Maillage BLE du scénario 3 : trois périphériques « STeaMi-P1 » à « P3 »
// (croquis scenario-3-peripheral-1 à 3) et trois relais « STeaMi-R1 » à
// « R3 » (croquis scenario-3-relay-1 à 3). P1 envoie sa distance à P2, P2 à
// P3 et P3 à P1, à travers les relais : un message arrive même quand le
// destinataire est hors de portée de l'émetteur.
//
// Ce périphérique mesure la distance et l'annonce 500 ms pour le suivant de
// la chaîne, puis écoute les relais environ 1 s. Il allume sa LED quand la distance
// reçue du précédent est sous 300 mm, et l'éteint sinon. L'écran montre
// « Périphérique » et son nom ; le moniteur série (115200 bauds) suit les
// envois et les réceptions. Le format des messages est dans mesh.h.
//
// La trame est octet pour octet celle du programme MicroPython : les cartes
// des deux langages se comprennent. Comme dans l'original, la distance vaut
// -1 quand le capteur ne voit rien ; le destinataire la traite comme « loin »
// et éteint sa LED, comme le programme MicroPython.

#include <STM32duinoBLE.h>
#include <utility/HCI.h>
#include <SteamiScreen.h>
#include <SteamiDistance.h>
#include "mesh.h"

const char DEVICE_NAME[] = "STeaMi-P1";
const int LED = LED_GREEN;

const int THRESHOLD_MM = 300;
const uint32_t ADV_MS = 500;         // annoncer chaque message 500 ms...
const uint32_t SCAN_MS = 1000;       // ...puis écouter les relais 1 s, et un peu plus
// Un temps au hasard s'ajoute à chaque écoute : sans lui, des cartes de même cycle
// peuvent rester calées ensemble et ne plus s'entendre.
const uint32_t JITTER_MS = 128;
const uint16_t ADV_INTERVAL = 160;   // 100 ms, en pas de 0,625 ms
const uint32_t DISPLAY_MS = 500;     // l'écran est redessiné toutes les 0,5 s

SteamiScreen screen;
SteamiDistance distance;

int self = -1;                       // rang de DEVICE_NAME dans NODES
int dst = -1;                        // le périphérique suivant
uint8_t seq = 0;
int lastSeq[NODE_COUNT];             // dernier numéro vu de chaque émetteur, -1 : aucun
MeshMessage sent;

// BLEAdvertisingData garde un pointeur vers la trame : elle reste en mémoire.
uint8_t advPayload[31];
BLEAdvertisingData advData;

bool advertising = false;
uint32_t phaseStart = 0;
uint32_t scanMs = SCAN_MS;            // durée de l'écoute en cours

// P1 envoie à P2, P2 à P3 et P3 à P1.
int nextPeripheral(int index) {
  int peripherals[NODE_COUNT];
  int count = 0, here = 0;
  for (int i = 0; i < NODE_COUNT; i++) {
    if (strncmp(NODES[i], "STeaMi-P", 8) == 0) {
      if (i == index) here = count;
      peripherals[count++] = i;
    }
  }
  return peripherals[(here + 1) % count];
}

// Un octet au hasard, tiré par la puce radio (HCI LE Rand).
uint8_t randomByte() {
  uint8_t r[8];
  if (HCI.leRand(r) == 0) {
    return r[0];
  }
  return micros() & 0xFF;            // la radio n'a pas répondu
}

// === Envoyer la distance locale ===
void startAdvertising() {
  seq = (seq + 1) % 256;
  sent = MeshMessage{(uint8_t)self, (uint8_t)dst, seq, 0, (int16_t)distance.read()};
  advData.setRawData(advPayload, meshEncode(advPayload, DEVICE_NAME, sent));
  BLE.setAdvertisingData(advData);
  BLE.advertise();
  advertising = true;
  phaseStart = millis();
}

// === Recevoir les messages adressés à ce périphérique ===
void listen() {
  BLEDevice d = BLE.available();
  while (d) {
    String name = d.localName();
    if (name.startsWith("STeaMi-R")) {
      uint8_t adv[62];
      int n = d.advertisementData(adv, sizeof adv);
      MeshMessage m;
      if (meshDecode(adv, n, m) && m.dst == self && isNew(lastSeq, m.src, m.seq)) {
        digitalWrite(LED, (m.value >= 0 && m.value < THRESHOLD_MM) ? HIGH : LOW);  // -1 : « loin »
        Serial.print(DEVICE_NAME);
        Serial.print(" a reçu ");
        Serial.print(m.value);
        Serial.print(" mm de ");
        Serial.print(NODES[m.src]);
        Serial.print(" via ");
        Serial.print(name);
        Serial.print(" (");
        Serial.print(m.hop);
        Serial.println(" sauts)");
      }
    }
    d = BLE.available();
  }
}

void bleTask() {
  uint32_t now = millis();
  if (advertising) {
    if (now - phaseStart < ADV_MS) return;
    BLE.stopAdvertise();             // fin normale d'une annonce sans connexion
    Serial.print(DEVICE_NAME);
    Serial.print(" a envoyé ");
    Serial.print(sent.value);
    Serial.print(" mm à ");
    Serial.print(NODES[dst]);
    Serial.print(" (séq. ");
    Serial.print(seq);
    Serial.println(")");
    BLE.scan(true);                  // scan actif, avec les doublons
    advertising = false;
    phaseStart = now;
    scanMs = SCAN_MS + randomByte() % JITTER_MS;
  } else {
    listen();
    if (now - phaseStart < scanMs) return;
    BLE.stopScan();
    startAdvertising();
  }
}

void draw() {
  screen.clear();
  // Deux lignes centrées, espacées d'une hauteur de texte plus une marge
  const char label[] = "Périphérique";
  int step = screen.textHeight() + screen.width() * 2 / 128;
  int y = (screen.height() - step - screen.textHeight()) / 2;
  screen.text(label, (screen.width() - screen.textWidth(label)) / 2, y);
  screen.text(DEVICE_NAME, (screen.width() - screen.textWidth(DEVICE_NAME)) / 2, y + step);
  screen.show();
}

void setup() {
  Serial.begin(115200);
  screen.begin();                    // en premier, comme pour SteamiDisplay
  distance.begin();
  pinMode(LED, OUTPUT);
  digitalWrite(LED, LOW);
  for (int i = 0; i < NODE_COUNT; i++) lastSeq[i] = -1;
  self = nodeIndex(DEVICE_NAME);
  dst = nextPeripheral(self);
  if (!BLE.begin()) {
    Serial.println("BLE indisponible : vérifier la pile radio de la carte");
  }
  BLE.setConnectable(false);
  BLE.setAdvertisingInterval(ADV_INTERVAL);
  Serial.print("Périphérique ");
  Serial.print(DEVICE_NAME);
  Serial.print(" actif, envoie à ");
  Serial.println(NODES[dst]);
  // Départ au hasard : après un redémarrage, les relais ignoreraient une
  // reprise à 0 jusqu'à ce qu'elle rattrape le dernier numéro qu'ils ont vu.
  seq = randomByte();
  startAdvertising();
}

void loop() {
  static uint32_t lastDisplay = 0;
  BLE.poll();
  bleTask();
  if (millis() - lastDisplay >= DISPLAY_MS) {
    lastDisplay = millis();
    draw();
  }
}
