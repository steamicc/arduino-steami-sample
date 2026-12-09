// Activité « Scénario 2 : actionneur », portée du programme MicroPython
// activites/scenario-2-peripheral-2 :
// https://github.com/steamicc/micropython-steami-sample/blob/v1.0.0/examples/activites/scenario-2-peripheral-2/main.py
//
// Actionneur « STeaMi-A » du scénario à deux relais : capteur « STeaMi-S »
// (croquis scenario-2-peripheral-1), relais « STeaMi-R1 » (croquis
// scenario-2-relay-1), relais « STeaMi-R2 » (croquis scenario-2-relay-2),
// actionneur « STeaMi-A ». Il écoute 500 ms le code d'un octet de
// « STeaMi-R2… » et fait clignoter 200 ms la LED rouge (0 : sous 300 mm),
// verte (1 : de 300 à 600 mm) ou bleue (2 : au-delà de 600 mm). Il garde
// aussi les distances (2 octets) des cartes « STeaMi… » qu'il entend
// directement. L'écran montre les 4 dernières cartes entendues et le courant
// de la batterie ; le moniteur série (115200 bauds) suit le scan.
//
// Il lit les trames du programme MicroPython octet pour octet : les cartes
// des deux langages se comprennent. Comme dans l'original, il n'écoute que
// R2, ce qui oblige à passer par les deux relais, et il attend encore 550 ms
// après la fin du scan avant d'allumer la LED.

#include <STM32duinoBLE.h>
#include <SteamiScreen.h>
#include <SteamiBattery.h>

const char DEVICE_NAME[] = "STeaMi-A";
const uint32_t SCAN_MS = 500;              // durée de l'écoute
const uint32_t AFTER_SCAN_MS = SCAN_MS + 50;  // pause de l'original après le scan
const uint32_t BLINK_MS = 200;             // durée du clignotement
const uint32_t ENERGY_MS = 1000;           // une lecture du courant par seconde
const uint32_t DISPLAY_MS = 300;           // l'écran est redessiné toutes les 0,3 s
const int SHOWN = 4;                       // cartes affichées

SteamiScreen screen;
SteamiBattery battery;

int16_t energyCurrent = 0;                 // mA
bool hasPresence = false;                  // forwarded_presence n'est pas None
int forwardedPresence = 0;

// devices_distances : dernière valeur reçue de chaque carte, avec son heure.
struct Seen {
  bool used;
  char name[32];
  int value;
  uint32_t ms;
};
const int MAX_SEEN = 8;
Seen seen[MAX_SEEN];

enum Phase { SCANNING, AFTER_SCAN, BLINK };
Phase phase;
uint32_t phaseStart = 0;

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
  Serial.println("Tâche BLE : début du scan...");
  BLE.scan(true);                          // scan actif, avec les doublons
  Serial.println("Tâche BLE : scan en cours...");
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
      int manLen = extractManufacturerData(adv, n, &man);
      if (manLen == 2) {
        int distance = (int16_t)(man[0] | (man[1] << 8));  // struct.unpack("h")
        remember(name.c_str(), distance);
        Serial.print("Reçu de ");
        Serial.print(name);
        Serial.print(" : ");
        Serial.print(distance);
        Serial.println(" mm");
      } else if (manLen == 1 && name.startsWith("STeaMi-R2")) {
        forwardedPresence = (int8_t)man[0];  // struct.unpack("b")
        hasPresence = true;
        remember(name.c_str(), forwardedPresence);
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
      if (!hasPresence) {
        startScan();
        break;
      }
      if (forwardedPresence == 0) {
        digitalWrite(LED_RED, HIGH);
        Serial.println("Présence détectée à moins de 300 mm !");
      } else if (forwardedPresence == 1) {
        digitalWrite(LED_GREEN, HIGH);
        Serial.println("Présence détectée entre 300 mm et 600 mm !");
      } else if (forwardedPresence == 2) {
        digitalWrite(LED_BLUE, HIGH);
        Serial.println("Présence détectée au-delà de 600 mm !");
      }
      phase = BLINK;
      phaseStart = now;
      break;
    case BLINK:
      if (now - phaseStart < BLINK_MS) break;
      ledsOff();
      hasPresence = false;
      startScan();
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
