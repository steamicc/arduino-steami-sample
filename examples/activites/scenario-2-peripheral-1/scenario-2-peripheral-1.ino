// Activité « Scénario 2 : capteur », portée du programme MicroPython
// activites/scenario-2-peripheral-1 :
// https://github.com/steamicc/micropython-steami-sample/blob/v1.0.0/examples/activites/scenario-2-peripheral-1/main.py
//
// Nœud capteur « STeaMi-S » du scénario à deux relais : capteur « STeaMi-S »,
// relais « STeaMi-R1 » (croquis scenario-2-relay-1), relais « STeaMi-R2 »
// (croquis scenario-2-relay-2), actionneur « STeaMi-A » (croquis
// scenario-2-peripheral-2). Il mesure la distance toutes les secondes et
// l'annonce en BLE, sans connexion possible : son nom, puis la distance en mm
// dans les données du fabricant (entier signé de 2 octets, petit-boutiste,
// sans identifiant de fabricant). Chaque annonce dure 1 s, puis la carte se
// tait 200 ms. L'écran montre le nom, la distance et le courant de la
// batterie ; le moniteur série (115200 bauds) suit les annonces.
//
// C'est le capteur du scénario 1 (croquis scenario-1-peripheral-1), avec un
// écran redessiné toutes les 0,3 s au lieu de 0,5 s.
// La trame est octet pour octet celle du programme MicroPython (ni Flags ni
// réponse de scan) : les cartes des deux langages se comprennent.
// Comme dans l'original, la distance vaut -1 quand le capteur ne voit rien :
// le relais R1 la classe alors à moins de 300 mm.

#include <STM32duinoBLE.h>
#include <SteamiScreen.h>
#include <SteamiDistance.h>
#include <SteamiBattery.h>

const char DEVICE_NAME[] = "STeaMi-S";
const uint32_t ADV_MS = 1000;        // durée d'une annonce
const uint32_t ADV_PAUSE_MS = 200;   // silence entre deux annonces
const uint16_t ADV_INTERVAL = 240;   // 150 ms, en pas de 0,625 ms
const uint32_t SENSOR_MS = 1000;     // une mesure de distance par seconde
const uint32_t ENERGY_MS = 1000;     // une lecture du courant par seconde
const uint32_t DISPLAY_MS = 300;     // l'écran est redessiné toutes les 0,3 s

SteamiScreen screen;
SteamiDistance distance;
SteamiBattery battery;

int localDistance = 0;               // mm
int16_t energyCurrent = 0;           // mA

// BLEAdvertisingData garde un pointeur vers la trame : elle reste en mémoire.
uint8_t advPayload[31];
BLEAdvertisingData advData;

bool advertising = false;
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

void startAdvertising() {
  Serial.println("Tâche BLE : annonce en cours...");
  uint8_t manData[2] = {(uint8_t)(localDistance & 0xFF), (uint8_t)((localDistance >> 8) & 0xFF)};
  advData.setRawData(advPayload, buildPayload(advPayload, DEVICE_NAME, manData, 2));
  BLE.setAdvertisingData(advData);
  BLE.advertise();
  advertising = true;
  phaseStart = millis();
}

// Ligne posée à l'abscisse qui centre le modèle, comme text_x_center() de l'original.
void centered(const char* s, const char* model, int y) {
  int x = max((screen.width() - screen.textWidth(model)) / 2, 0);
  screen.text(s, x, y);
}

int u(int v128) {                    // SCREEN.u() : v sur un écran de 128 px
  return v128 * screen.width() / 128;
}

void draw() {
  // Trois lignes centrées, espacées d'une hauteur de texte plus une marge
  int y = u(50);
  int step = screen.textHeight() + u(2);
  char line[24];
  screen.clear();
  centered(DEVICE_NAME, DEVICE_NAME, y);
  snprintf(line, sizeof line, "Moi : %d", localDistance);
  centered(line, "Moi : XXX", y + step);
  snprintf(line, sizeof line, "I: %d.0 mA", energyCurrent);  // .1f d'un entier
  centered(line, "I: XX.X mA", y + 2 * step);
  screen.show();
}

void setup() {
  Serial.begin(115200);
  screen.begin();                    // en premier, comme pour SteamiDisplay
  distance.begin();
  battery.begin();
  Serial.print("Nom de la carte : ");
  Serial.println(DEVICE_NAME);
  if (!BLE.begin()) {
    Serial.println("Échec de l'initialisation BLE : vérifier la pile radio de la carte");
  }
  BLE.setConnectable(false);
  BLE.setAdvertisingInterval(ADV_INTERVAL);
  localDistance = distance.read();
  energyCurrent = battery.current();
  startAdvertising();
}

void loop() {
  static uint32_t lastSensor = millis(), lastEnergy = millis(), lastDisplay = 0;
  BLE.poll();
  uint32_t now = millis();

  if (advertising && now - phaseStart >= ADV_MS) {
    BLE.stopAdvertise();
    Serial.println("Annonce expirée (non connectable).");
    advertising = false;
    phaseStart = now;
  } else if (!advertising && now - phaseStart >= ADV_PAUSE_MS) {
    startAdvertising();
  }

  if (now - lastSensor >= SENSOR_MS) {
    lastSensor = now;
    localDistance = distance.read();
  }
  if (now - lastEnergy >= ENERGY_MS) {
    lastEnergy = now;
    energyCurrent = battery.current();
  }
  if (now - lastDisplay >= DISPLAY_MS) {
    lastDisplay = now;
    draw();
  }
}
