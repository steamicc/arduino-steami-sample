// Sous-menu BLE : RECEVOIR cherche les appareils BLE proches pendant 1 s et
// les montre un par un (A/B pour passer de l'un à l'autre, MENU pour revenir) ;
// ÉMETTRE lance l'échange de distance entre cartes STeaMi d'advertizing.cpp
// (ble.py).
//
// Corrections : l'original plantait quand la recherche ne trouvait rien (il
// affichait le premier résultat avant de tester la liste) et n'affichait donc
// jamais « Aucun résultat » ; ici « Aucun résultat » reste à l'écran jusqu'au prochain
// bouton. Le code mort de ble.py (make_payload, ble_emit) n'est pas repris.
// La recherche de STM32duinoBLE est active : elle lit aussi les noms envoyés
// dans les réponses de scan, que la recherche passive de l'original ne voyait
// pas (« Nom : None »).

#include "demo.h"

#include <STM32duinoBLE.h>

bool bleReady = false;

static const char* const BLE_ITEMS[] = {"RECEVOIR", "ÉMETTRE", "QUITTER"};
static const int BLE_COUNT = sizeof BLE_ITEMS / sizeof BLE_ITEMS[0];

static const uint32_t RECEIVE_SCAN_MS = 1000;
static const int MAX_RESULTS = 32;

struct ScanResult {
  char mac[13];  // 12 chiffres hexadécimaux en majuscules, sans « : »
  int rssi;
  char name[30];  // vide : pas de nom
};

static ScanResult results[MAX_RESULTS];

void bleBegin() {
  bleReady = BLE.begin();
  if (!bleReady) {
    Serial.println("BLE indisponible : vérifier la pile radio de la carte");
    return;
  }
  BLE.setDeviceName("STeaMi");
}

// Adresse « aa:bb:cc:dd:ee:ff » en « AABBCCDDEEFF ».
static void macDigits(const String& address, char out[13]) {
  size_t n = 0;
  for (size_t i = 0; i < address.length() && n < 12; i++) {
    char c = address[i];
    if (c != ':') out[n++] = toupper(c);
  }
  out[n] = '\0';
}

static int bleReceive() {
  Serial.println("DÉBUT DU SCAN BLE");
  int count = 0;
  if (bleReady) {
    BLE.scan(true);  // avec les doublons, retirés ci-dessous comme dans l'original
    uint32_t start = millis();
    while (millis() - start < RECEIVE_SCAN_MS) {
      BLEDevice device = BLE.available();
      if (!device) continue;
      char mac[13];
      macDigits(device.address(), mac);
      // Retire les adresses MAC en double
      bool seen = false;
      for (int i = 0; i < count && !seen; i++) seen = strcmp(results[i].mac, mac) == 0;
      if (seen || count >= MAX_RESULTS) continue;
      ScanResult& r = results[count++];
      strcpy(r.mac, mac);
      r.rssi = device.rssi();
      String name = device.localName();
      strncpy(r.name, name.c_str(), sizeof r.name - 1);
      r.name[sizeof r.name - 1] = '\0';
    }
    BLE.stopScan();
  }
  Serial.println("FIN DU SCAN BLE");
  return count;
}

static void displayReceive(int count) {
  Serial.println("RÉSULTATS DU SCAN BLE");

  if (count == 0) {
    Serial.println("Aucun résultat à afficher.");
    screen.clear();
    screen.title("RÉSULTATS", STEAMI_WHITE);
    displayLine("Aucun résultat", 50);
    screen.show();
    waitForButton();
    return;
  }

  int resultIndex = 0;
  for (;;) {
    const ScanResult& r = results[resultIndex];
    const char* name = r.name[0] ? r.name : "None";
    char line[48];
    Serial.print(resultIndex + 1);
    Serial.print("/");
    Serial.print(count);
    Serial.print(" : ");
    Serial.print(r.mac);
    Serial.print(" rssi=");
    Serial.print(r.rssi);
    Serial.print(" nom=");
    Serial.println(name);

    screen.clear();
    screen.title("RÉSULTATS", STEAMI_WHITE);
    snprintf(line, sizeof line, "%d/%d", resultIndex + 1, count);
    displayLine(line, 32);
    displayLine("Adresse MAC :", 44);
    displayLine(r.mac, 54);
    snprintf(line, sizeof line, "RSSI : %d", r.rssi);
    displayLine(line, 70);
    snprintf(line, sizeof line, "Nom : %s", name);
    displayLine(line, 82);
    screen.show();

    SteamiButton btn = waitForButton();
    if (btn == SteamiButton::A) {
      resultIndex--;
    } else if (btn == SteamiButton::B) {
      resultIndex++;
    } else if (btn == SteamiButton::MENU) {
      break;
    }
    resultIndex = wrapIndex(resultIndex, count);
  }
}

static void runBle(int bleIndex) {
  if (bleIndex == 0) {
    Serial.println("BLE RECEVOIR");
    screen.clear();
    screen.text("SCAN BLE ... ", SteamiAt::CENTER, STEAMI_WHITE);
    screen.show();
    int count = bleReceive();
    displayReceive(count);
  } else if (bleIndex == 1) {
    Serial.println("BLE ÉMETTRE");
    runBleAdv();
    delay(200);
  }
}

void bleMenu() {
  Serial.println("--- BLE ---");

  int bleIndex = 0;
  displayMenu("BLE", BLE_ITEMS, BLE_COUNT, bleIndex);

  for (;;) {
    SteamiButton btn = waitForButton();
    if (btn == SteamiButton::A) {
      bleIndex--;
    } else if (btn == SteamiButton::B) {
      bleIndex++;
    } else if (btn == SteamiButton::MENU) {
      if (bleIndex == BLE_COUNT - 1) break;  // QUITTER
      runBle(bleIndex);
    }
    bleIndex = wrapIndex(bleIndex, BLE_COUNT);
    displayMenu("BLE", BLE_ITEMS, BLE_COUNT, bleIndex);
  }
}
