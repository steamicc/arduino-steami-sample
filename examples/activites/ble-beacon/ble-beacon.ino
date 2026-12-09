// Balise BLE : la carte annonce son nom STeaMi-XXXX (fin de son adresse MAC)
// et sa température dans les données fabricant de son annonce. L'écran montre
// la température et le nom annoncé. Une application comme nRF Connect lit la trame.
//
// Portage du programme activites/ble-beacon de micropython-steami-sample. La trame est
// la même octet pour octet, pour qu'un scanner lise de la même façon une carte
// programmée en MicroPython ou en Arduino :
//   - drapeaux 0x06 (LE General Discoverable, BR/EDR non pris en charge) ;
//   - nom complet « STeaMi-XXXX » (les deux derniers octets de l'adresse MAC) ;
//   - données fabricant : l'identifiant 0xFFFF (réservé aux essais), puis la
//     température x 100 (centièmes de degré) en int16 petit-boutiste.
// L'annonce n'est pas connectable.

#include <STM32duinoBLE.h>
#include <SteamiScreen.h>
#include <SteamiTemperature.h>

const uint16_t INTERVALLE_ANNONCE = 320;  // 200 ms, en unités de 0,625 ms
const uint32_t PERIODE_CAPTEUR_MS = 1000;
const uint32_t PERIODE_ECRAN_MS = 500;
const uint16_t COMPANY_ID = 0xFFFF;       // réservé aux essais et aux prototypes

SteamiScreen ecran;
SteamiTemperature capteur;

char nom[12];                             // "STeaMi-XXXX"
float temperature = 0.0f;

// La pile BLE garde l'adresse de la trame, pas une copie : elle reste globale.
uint8_t trame[31];
BLEAdvertisingData annonce;

// "STeaMi-XXXX" : XXXX = les deux derniers octets de l'adresse MAC.
void nomDepuisMac(const char* prefixe, char* sortie, size_t taille) {
  String mac = BLE.address();             // "xx:xx:xx:xx:xx:xx"
  mac.toUpperCase();
  snprintf(sortie, taille, "%s-%c%c%c%c", prefixe, mac[12], mac[13], mac[15], mac[16]);
}

// Chaque champ : longueur (type + données), type, données.
int construireTrame(int16_t brute) {
  int n = 0;
  trame[n++] = 2;                         // drapeaux
  trame[n++] = 0x01;
  trame[n++] = 0x06;
  int l = strlen(nom);                    // nom complet
  trame[n++] = l + 1;
  trame[n++] = 0x09;
  memcpy(trame + n, nom, l);
  n += l;
  trame[n++] = 5;                         // données fabricant, en petit-boutiste
  trame[n++] = 0xFF;
  trame[n++] = COMPANY_ID & 0xFF;
  trame[n++] = COMPANY_ID >> 8;
  trame[n++] = (uint16_t)brute & 0xFF;
  trame[n++] = (uint16_t)brute >> 8;
  return n;
}

void annoncer() {
  int n = construireTrame((int16_t)(temperature * 100));  // 2 décimales gardées
  annonce.setRawData(trame, n);
  BLE.setAdvertisingData(annonce);
  BLE.advertise();                        // relance l'annonce avec la nouvelle trame
}

void setup() {
  Serial.begin(115200);
  ecran.begin();                          // en premier : l'image de l'écran demande beaucoup de RAM
  capteur.begin();
  if (!BLE.begin()) {
    Serial.println("BLE indisponible : vérifier la pile radio de la carte");
  }
  nomDepuisMac("STeaMi", nom, sizeof nom);
  Serial.print("Nom de la carte : ");
  Serial.println(nom);
  BLE.setConnectable(false);
  BLE.setAdvertisingInterval(INTERVALLE_ANNONCE);
  annoncer();
}

void loop() {
  static uint32_t dernierCapteur = 0, dernierEcran = 0;
  BLE.poll();

  if (millis() - dernierCapteur >= PERIODE_CAPTEUR_MS) {
    dernierCapteur = millis();
    float v = capteur.read();
    if (!isnan(v)) {                      // NAN quand aucun capteur ne répond : garder la dernière valeur
      temperature = v;
    }
    annoncer();
  }

  if (millis() - dernierEcran >= PERIODE_ECRAN_MS) {
    dernierEcran = millis();
    ecran.clear();
    ecran.title("BALISE BLE");
    ecran.value(temperature, "C");        // une décimale, comme f"{temperature:.1f}"
    ecran.subtitle(nom, "Annonce en cours");
    ecran.show();
  }
}
