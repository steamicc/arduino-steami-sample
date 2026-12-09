// Activité « Scénario 2 : premier relais », portée du programme MicroPython
// activites/scenario-2-relay-1 :
// https://github.com/steamicc/micropython-steami-sample/blob/v1.0.0/examples/activites/scenario-2-relay-1/main.py
//
// Premier relais « STeaMi-R1 » du scénario à deux relais : capteur
// « STeaMi-S » (croquis scenario-2-peripheral-1), relais « STeaMi-R1 »,
// relais « STeaMi-R2 » (croquis scenario-2-relay-2), actionneur « STeaMi-A »
// (croquis scenario-2-peripheral-2). Il écoute 500 ms les annonces des cartes
// « STeaMi… » qui portent une distance (2 octets) et retient la dernière
// reçue d'un « STeaMi-S… ». Il la classe sur trois niveaux : 0 sous 300 mm
// (LED rouge), 1 sous 600 mm (LED verte), 2 au-delà (LED bleue), et annonce
// ce code d'un octet 500 ms sous son nom. L'écran montre les 4 dernières
// cartes entendues et le courant de la batterie ; le moniteur série
// (115200 bauds) suit le scan et les annonces.
//
// Les trames sont octet pour octet celles du programme MicroPython (ni Flags
// ni réponse de scan) : les cartes des deux langages se comprennent.
// Attention : le code 0 veut dire « proche » ici, et « loin » dans le
// scénario 1 ; ne pas faire tourner les deux scénarios à portée l'un de
// l'autre. Comme dans l'original, le relais attend encore 550 ms après la fin
// du scan avant d'annoncer, puis 200 ms à chaque tour. Une distance de -1
// (le capteur ne voit rien) donne le code 2 « loin », comme dans le programme
// MicroPython.

#include <STM32duinoBLE.h>
#include <SteamiScreen.h>
#include <SteamiBattery.h>

const char DEVICE_NAME[] = "STeaMi-R1";
const uint32_t SCAN_MS = 500;              // durée de l'écoute
const uint32_t AFTER_SCAN_MS = SCAN_MS + 50;  // pause de l'original après le scan
const uint32_t ADV_MS = 500;               // durée de l'annonce de la commande
const uint32_t ADV_PAUSE_MS = 200;         // silence à la fin de chaque tour
const uint16_t ADV_INTERVAL = 240;         // 150 ms, en pas de 0,625 ms
const int NEAR_MM = 300;                   // en dessous : code 0, LED rouge
const int MIDDLE_MM = 600;                 // en dessous : code 1, LED verte ; au-delà : code 2, LED bleue
const uint32_t ENERGY_MS = 1000;           // une lecture du courant par seconde
const uint32_t DISPLAY_MS = 300;           // l'écran est redessiné toutes les 0,3 s
const int SHOWN = 4;                       // cartes affichées

SteamiScreen screen;
SteamiBattery battery;

int16_t energyCurrent = 0;                 // mA
bool hasForwarded = false;                 // forwarded_distance n'est pas None
int forwardedDistance = 0;

// devices_distances : dernière valeur reçue de chaque carte, avec son heure.
struct Seen {
  bool used;
  char name[32];
  int value;
  uint32_t ms;
};
const int MAX_SEEN = 8;
Seen seen[MAX_SEEN];

// BLEAdvertisingData garde un pointeur vers la trame : elle reste en mémoire.
uint8_t advPayload[31];
BLEAdvertisingData advData;

enum Phase { SCANNING, AFTER_SCAN, ADVERTISING, ADV_PAUSE };
Phase phase;
uint32_t phaseStart = 0;

// La trame de advertising_payload() du programme MicroPython : le nom complet
// (type 0x09) puis les données du fabricant (type 0xFF), sans Flags.
int buildPayload(uint8_t* out, const char* name, const uint8_t* data, int n) {
  int nameLen = strlen(name);
  int i = 0;
  out[i++] = nameLen + 1;
  out[i++] = 0x09;
  memcpy(out + i, name, nameLen);
  i += nameLen;
  out[i++] = n + 1;
  out[i++] = 0xFF;
  memcpy(out + i, data, n);
  return i + n;
}

// extract_manufacturer_data() : les octets du premier champ 0xFF de la trame.
int extractManufacturerData(const uint8_t* adv, int n, const uint8_t** data) {
  int i = 0;
  while (i + 1 < n) {
    int length = adv[i];
    if (length == 0) break;
    if (adv[i + 1] == 0xFF) {
      int end = min(i + 1 + length, n);
      *data = adv + i + 2;
      return max(end - (i + 2), 0);
    }
    i += 1 + length;
  }
  return 0;
}

void remember(const char* name, int value) {
  int slot = -1, oldest = 0;
  for (int i = 0; i < MAX_SEEN; i++) {
    if (seen[i].used && strcmp(seen[i].name, name) == 0) { slot = i; break; }
    if (!seen[i].used && slot < 0) slot = i;
    if (seen[i].ms < seen[oldest].ms) oldest = i;
  }
  if (slot < 0) slot = oldest;
  seen[slot].used = true;
  strncpy(seen[slot].name, name, sizeof seen[slot].name - 1);
  seen[slot].name[sizeof seen[slot].name - 1] = '\0';
  seen[slot].value = value;
  seen[slot].ms = millis();
}

void startScan() {
  Serial.println("Tâche BLE : scan en cours...");
  BLE.scan(true);                          // scan actif, avec les doublons
  phase = SCANNING;
  phaseStart = millis();
}

void listen() {
  BLEDevice d = BLE.available();
  while (d) {
    String name = d.localName();
    if (name.length() > 0 && name.startsWith("STeaMi") && name != DEVICE_NAME) {
      uint8_t adv[62];
      int n = d.advertisementData(adv, sizeof adv);
      const uint8_t* man = nullptr;
      if (extractManufacturerData(adv, n, &man) == 2) {
        int distance = (int16_t)(man[0] | (man[1] << 8));  // struct.unpack("h")
        remember(name.c_str(), distance);
        Serial.print("Reçu de ");
        Serial.print(name);
        Serial.print(" : ");
        Serial.print(distance);
        Serial.println(" mm");
        if (name.startsWith("STeaMi-S")) {
          forwardedDistance = distance;
          hasForwarded = true;
        }
      }
    }
    d = BLE.available();
  }
}

void ledsOff() {
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_BLUE, LOW);
}

void bleTask() {
  uint32_t now = millis();
  switch (phase) {
    case SCANNING:
      listen();
      if (now - phaseStart >= SCAN_MS) {
        BLE.stopScan();
        phase = AFTER_SCAN;
        phaseStart = now;
      }
      break;
    case AFTER_SCAN:
      if (now - phaseStart < AFTER_SCAN_MS) break;
      if (!hasForwarded) {
        phase = ADV_PAUSE;
        phaseStart = now;
        break;
      }
      Serial.print(DEVICE_NAME);
      Serial.print(" annonce la distance : ");
      Serial.print(forwardedDistance);
      Serial.println(" mm");
      {
        uint8_t code;
        if (forwardedDistance >= 0 && forwardedDistance < NEAR_MM) {  // -1 : rien à portée, « loin »
          code = 0;
          digitalWrite(LED_RED, HIGH);
        } else if (forwardedDistance >= 0 && forwardedDistance < MIDDLE_MM) {
          code = 1;
          digitalWrite(LED_GREEN, HIGH);
        } else {
          code = 2;
          digitalWrite(LED_BLUE, HIGH);
        }
        advData.setRawData(advPayload, buildPayload(advPayload, DEVICE_NAME, &code, 1));
        BLE.setAdvertisingData(advData);
        BLE.advertise();
      }
      phase = ADVERTISING;
      phaseStart = now;
      break;
    case ADVERTISING:
      if (now - phaseStart < ADV_MS) break;
      BLE.stopAdvertise();
      Serial.println("Annonce expirée.");
      ledsOff();
      hasForwarded = false;
      phase = ADV_PAUSE;
      phaseStart = now;
      break;
    case ADV_PAUSE:
      if (now - phaseStart >= ADV_PAUSE_MS) startScan();
      break;
  }
}

// Ligne posée à l'abscisse qui centre le modèle, comme text_x_center() de l'original.
void centered(const char* s, const char* model, int y) {
  int x = max((screen.width() - screen.textWidth(model)) / 2, 0);
  screen.text(s, x, y);
}

int u(int v128) {                          // SCREEN.u() : v sur un écran de 128 px
  return v128 * screen.width() / 128;
}

void draw() {
  screen.clear();
  screen.text(DEVICE_NAME, SteamiAt::N);

  // Les cartes entendues le plus récemment d'abord
  bool shown[MAX_SEEN] = {};
  // Une hauteur de texte plus une marge entre deux lignes
  int y = u(40);
  int step = screen.textHeight() + u(2);
  char line[48];
  for (int k = 0; k < SHOWN; k++) {
    int best = -1;
    for (int i = 0; i < MAX_SEEN; i++) {
      if (seen[i].used && !shown[i] && (best < 0 || seen[i].ms > seen[best].ms)) best = i;
    }
    if (best < 0) break;
    shown[best] = true;
    const char* name = seen[best].name;
    int len = strlen(name);
    snprintf(line, sizeof line, "%s: %d", len > 4 ? name + len - 4 : name, seen[best].value);  // name[-4:]
    centered(line, "XXXX: XXX", y);
    y += step;
  }

  snprintf(line, sizeof line, "I: %d.0 mA", energyCurrent);  // .1f d'un entier
  centered(line, "I: XX.X mA", y + u(5));
  screen.show();
}

void setup() {
  Serial.begin(115200);
  screen.begin();                          // en premier, comme pour SteamiDisplay
  battery.begin();
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);
  ledsOff();
  Serial.print("Nom de la carte : ");
  Serial.println(DEVICE_NAME);
  if (!BLE.begin()) {
    Serial.println("Échec de l'initialisation BLE : vérifier la pile radio de la carte");
  }
  BLE.setConnectable(false);
  BLE.setAdvertisingInterval(ADV_INTERVAL);
  energyCurrent = battery.current();
  startScan();
}

void loop() {
  static uint32_t lastEnergy = millis(), lastDisplay = 0;
  BLE.poll();
  bleTask();
  uint32_t now = millis();
  if (now - lastEnergy >= ENERGY_MS) {
    lastEnergy = now;
    energyCurrent = battery.current();
  }
  if (now - lastDisplay >= DISPLAY_MS) {
    lastDisplay = now;
    draw();
  }
}
