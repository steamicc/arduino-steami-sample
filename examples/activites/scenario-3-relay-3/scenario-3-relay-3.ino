// Activité « Scénario 3 : relais R3 », portée du programme MicroPython
// activites/scenario-3-relay-3 (avec relay_base.py et mesh.py) :
// https://github.com/steamicc/micropython-steami-sample/blob/v1.0.0/examples/activites/scenario-3-relay-3/main.py
//
// Maillage BLE du scénario 3 : trois périphériques « STeaMi-P1 » à « P3 »
// (croquis scenario-3-peripheral-1 à 3) et trois relais « STeaMi-R1 » à
// « R3 » (croquis scenario-3-relay-1 à 3). Ensemble, les relais forment un
// maillage : un message de P1 arrive à P2 même quand P2 est hors de portée
// de P1.
//
// Ce relais écoute environ 800 ms toutes les cartes du maillage, puis réannonce
// 300 ms sous son nom chaque nouveau message, avec un relais de plus (hop).
// Il jette un message déjà passé par 3 relais ou déjà vu. L'écran montre son
// nom et « Relais maillé » ; le moniteur série (115200 bauds) suit les
// messages relayés. Le format des messages est dans mesh.h.
//
// Les trames sont octet pour octet celles du programme MicroPython : les
// cartes des deux langages se comprennent. L'original n'a pas de limite au
// nombre de messages d'un tour ; ici, au-delà de MAX_FORWARD, les suivants
// attendent le tour d'après (un périphérique les réannonce de toute façon).

#include <STM32duinoBLE.h>
#include <SteamiScreen.h>
#include <utility/HCI.h>
#include "mesh.h"

const char DEVICE_NAME[] = "STeaMi-R3";

const uint32_t SCAN_MS = 800;        // écouter 800 ms (et jusqu'à JITTER_MS de plus)...
const uint32_t ADV_MS = 300;         // ...puis réannoncer chaque nouveau message 300 ms
// Un temps au hasard s'ajoute à chaque écoute : sans lui, des cartes de même cycle
// peuvent rester calées ensemble et ne plus s'entendre.
const uint32_t JITTER_MS = 128;
const uint16_t ADV_INTERVAL = 160;   // 100 ms, en pas de 0,625 ms
const uint32_t DISPLAY_MS = 500;     // l'écran est redessiné toutes les 0,5 s
const int MAX_FORWARD = 16;          // messages réannoncés au plus par tour

SteamiScreen screen;

int self = -1;                       // rang de DEVICE_NAME dans NODES
int lastSeq[NODE_COUNT];             // dernier numéro vu de chaque émetteur, -1 : aucun
MeshMessage toForward[MAX_FORWARD];
int forwardCount = 0;
int forwardIndex = 0;

// BLEAdvertisingData garde un pointeur vers la trame : elle reste en mémoire.
uint8_t advPayload[31];
BLEAdvertisingData advData;

enum Phase { SCANNING, FORWARDING };
Phase phase;
uint32_t phaseStart = 0;
uint32_t scanMs = SCAN_MS;

// Graine du hasard, tirée par la puce radio (HCI LE Rand) : sans elle, random() donne la
// même suite sur toutes les cartes.
void seedRandom() {
  uint32_t r[2];
  randomSeed(HCI.leRand((uint8_t*)r) == 0 ? r[0] : micros());
}

void startScan() {
  forwardCount = 0;
  BLE.scan(true);                    // scan actif, avec les doublons
  phase = SCANNING;
  scanMs = SCAN_MS + random(JITTER_MS);
  phaseStart = millis();
}

// === Relever les nouveaux messages ===
void listen() {
  BLEDevice d = BLE.available();
  while (d) {
    String name = d.localName();
    if (name.length() > 0 && name != DEVICE_NAME && nodeIndex(name.c_str()) >= 0) {
      uint8_t adv[62];
      int n = d.advertisementData(adv, sizeof adv);
      MeshMessage m;
      if (meshDecode(adv, n, m) && m.src != self && m.hop < MAX_HOPS
          && forwardCount < MAX_FORWARD && isNew(lastSeq, m.src, m.seq)) {
        toForward[forwardCount++] = m;
      }
    }
    d = BLE.available();
  }
}

// === Les réannoncer, avec un relais de plus ===
void forward(int i) {
  MeshMessage m = toForward[i];
  m.hop++;
  Serial.print(DEVICE_NAME);
  Serial.print(" relaie ");
  Serial.print(m.value);
  Serial.print(" mm de ");
  Serial.print(NODES[m.src]);
  Serial.print(" à ");
  Serial.print(NODES[m.dst]);
  Serial.print(" (saut ");
  Serial.print(m.hop);
  Serial.println(")");
  advData.setRawData(advPayload, meshEncode(advPayload, DEVICE_NAME, m));
  BLE.setAdvertisingData(advData);
  BLE.advertise();
  phaseStart = millis();
}

void bleTask() {
  uint32_t now = millis();
  if (phase == SCANNING) {
    listen();
    if (now - phaseStart < scanMs) return;
    BLE.stopScan();
    if (forwardCount == 0) {
      startScan();
      return;
    }
    phase = FORWARDING;
    forwardIndex = 0;
    forward(forwardIndex);
  } else {
    if (now - phaseStart < ADV_MS) return;
    BLE.stopAdvertise();             // fin normale d'une annonce sans connexion
    forwardIndex++;
    if (forwardIndex < forwardCount) {
      forward(forwardIndex);
    } else {
      startScan();
    }
  }
}

void draw() {
  screen.clear();
  screen.text(DEVICE_NAME, SteamiAt::N);
  // 13 caractères : sur la ligne du milieu, où le cercle est le plus large
  const char label[] = "Relais maillé";
  int y = (screen.height() - screen.textHeight()) / 2;
  screen.text(label, (screen.width() - screen.textWidth(label)) / 2, y);
  screen.show();
}

void setup() {
  Serial.begin(115200);
  screen.begin();                    // en premier, comme pour SteamiDisplay
  for (int i = 0; i < NODE_COUNT; i++) lastSeq[i] = -1;
  self = nodeIndex(DEVICE_NAME);
  if (!BLE.begin()) {
    Serial.println("BLE indisponible : vérifier la pile radio de la carte");
  }
  seedRandom();
  BLE.setConnectable(false);
  BLE.setAdvertisingInterval(ADV_INTERVAL);
  Serial.print("Relais ");
  Serial.print(DEVICE_NAME);
  Serial.println(" actif");
  startScan();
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
