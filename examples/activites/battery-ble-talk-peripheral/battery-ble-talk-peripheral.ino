// Activité « Consommation d'une connexion BLE, côté périphérique » : portage du
// programme MicroPython activites/battery-ble-talk-peripheral de
// micropython-steami-sample. L'autre carte fait tourner battery-ble-talk-central (ou
// le programme MicroPython central).
//
// La carte, nommée STeaMi- suivi des 2 derniers octets de son adresse, annonce toutes
// les 250 ms un service Environmental Sensing (0x181A) avec deux caractéristiques :
//   0x2A6E : la distance du capteur VL53L1X en mm, int16 petit-boutiste, mise à jour
//            chaque seconde (lecture et notification) ;
//   12345678-1234-5678-1234-56789abcdef0 : le central y écrit son nom.
// L'écran montre le nom de la carte, le client connecté (ou « Aucun appareil ») et la
// distance. Le port série donne le courant moyen de la batterie pendant l'annonce
// (0,25 s) et pendant l'attente du nom du client (1 s), une mesure toutes les 0,25 s.
//
// Comme en MicroPython, un seul central se connecte à la fois : la liste des clients a
// 0 ou 1 nom, et A et B ne font que changer de ligne dans cette liste. MENU ne fait
// rien. Bogues du programme MicroPython corrigés : A ou B sans client arrêtait le
// programme (division par zéro), et un client parti sans donner son nom aussi.
//
// La trame d'annonce est celle d'aioble en MicroPython : drapeaux, service 0x181A, nom
// complet et apparence « thermomètre » (768).
//
// Mesures valables sur batterie, USB débranché : avec l'USB, la jauge voit la charge
// (courant positif). Le courant est négatif en décharge, le croquis change son signe
// pour afficher une consommation positive.
//
// Sans jauge de batterie (BQ27441 absente, erreur E10), le croquis le dit sur le port série et
// à l'écran au lieu de mesurer 0 mA, puis attend sans rien faire (RESET le relance).

#include <STM32duinoBLE.h>
#include <SteamiBattery.h>
#include <SteamiButtons.h>
#include <SteamiDistance.h>
#include <SteamiScreen.h>

const unsigned long ATTENTE_NOM_MS = 5000;
const uint16_t APPARENCE_THERMOMETRE = 768;

SteamiScreen ecran;
SteamiBattery batterie;
SteamiDistance distance;
SteamiButtons boutons;

BLEService service("181A");
BLECharacteristic distanceCar("2A6E", BLERead | BLENotify, 2, true);
BLECharacteristic nomCar("12345678-1234-5678-1234-56789abcdef0", BLEWrite, 20);

char nomCarte[12];  // "STeaMi-XXXX"

// --- Mesure du courant, sans bloquer loop() ----------------------------------

// Une série de lectures du courant, une toutes les 0,25 s pendant duree ms.
struct Mesure {
  const char* nom;
  unsigned long debut;
  unsigned long duree;
  unsigned long prochaine;
  long somme;
  int n;
  bool active;
};

Mesure mesureAnnonce;
Mesure mesureConnexion;

void demarrerMesure(Mesure& m, const char* nom, unsigned long duree) {
  m.nom = nom;
  m.debut = millis();
  m.duree = duree;
  m.prochaine = m.debut;
  m.somme = 0;
  m.n = 0;
  m.active = true;
}

// À appeler dans loop() : lit le courant quand c'est l'heure, puis écrit la moyenne.
void suivreMesure(Mesure& m) {
  if (!m.active) {
    return;
  }
  unsigned long maintenant = millis();
  if (maintenant - m.debut >= m.duree) {
    m.active = false;
    Serial.print("[");
    Serial.print(m.nom);
    Serial.print("] Moyenne ");
    Serial.print(m.n > 0 ? (float)m.somme / m.n : 0.0f, 2);
    Serial.println(" mA");
  } else if ((long)(maintenant - m.prochaine) >= 0) {
    m.somme += -batterie.current();  // négatif en décharge : consommation positive
    m.n++;
    m.prochaine += 250;
  }
}

// --- BLE ---------------------------------------------------------------------

uint8_t trame[31];  // la trame doit rester en mémoire pendant l'annonce
BLEAdvertisingData donneesAnnonce;

// Trame d'annonce d'aioble : drapeaux, service 0x181A, nom complet, apparence.
void preparerAnnonce() {
  int n = strlen(nomCarte);
  int i = 0;
  trame[i++] = 2;
  trame[i++] = 0x01;  // drapeaux
  trame[i++] = 0x06;  // découvrable, sans BR/EDR
  trame[i++] = 3;
  trame[i++] = 0x03;  // liste complète des services 16 bits
  trame[i++] = 0x1A;
  trame[i++] = 0x18;
  trame[i++] = n + 1;
  trame[i++] = 0x09;  // nom complet
  memcpy(trame + i, nomCarte, n);
  i += n;
  trame[i++] = 3;
  trame[i++] = 0x19;  // apparence
  trame[i++] = APPARENCE_THERMOMETRE & 0xFF;
  trame[i++] = APPARENCE_THERMOMETRE >> 8;
  donneesAnnonce.setRawData(trame, i);
  BLE.setAdvertisingData(donneesAnnonce);
}

bool connecte = false;
bool attenteNom = false;
unsigned long debutConnexion = 0;
char nomClient[21] = "";
const char* clients[1] = {nomClient};
int nClients = 0;  // 0 ou 1 : un seul central à la fois
int indexClient = 0;

// Suit la connexion du central et l'écriture de son nom.
void suivreConnexion() {
  BLEDevice central = BLE.central();
  if (!connecte && central && central.connected()) {
    connecte = true;
    Serial.print("Connexion de ");
    Serial.println(central.address());
    demarrerMesure(mesureConnexion, "Connexion", 1000);
    attenteNom = true;
    debutConnexion = millis();
  }
  if (!connecte) {
    return;
  }
  if (attenteNom) {
    if (nomCar.written()) {
      int n = min(nomCar.valueLength(), (int)sizeof nomClient - 1);
      memcpy(nomClient, nomCar.value(), n);
      nomClient[n] = '\0';
      nClients = 1;
      attenteNom = false;
      Serial.print("Nom du client reçu : ");
      Serial.println(nomClient);
    } else if (millis() - debutConnexion >= ATTENTE_NOM_MS) {
      attenteNom = false;
      Serial.println("Aucun nom de client reçu.");
    }
  }
  if (!BLE.connected()) {  // la bibliothèque relance l'annonce
    connecte = false;
    attenteNom = false;
    nClients = 0;
    indexClient = 0;
    nomCar.written();  // oublie une écriture arrivée trop tard
    demarrerMesure(mesureAnnonce, "Annonce", 250);
  }
}

// --- Programme ---------------------------------------------------------------

int dist = 0;  // dernière distance lue, en mm

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image prend beaucoup de mémoire
  if (!batterie.begin()) {
    Serial.print("Pas de jauge : ");
    Serial.println(batterie.error());
    ecran.clear();
    ecran.title("BATTERIE");
    ecran.subtitle("Pas de jauge", batterie.error());
    ecran.show();
    while (true) {
      delay(1000);
    }
  }
  distance.begin();
  boutons.begin();
  if (!BLE.begin()) {
    Serial.println("BLE indisponible : vérifier la pile radio de la carte");
  }
  String adresse = BLE.address();  // "aa:bb:cc:dd:ee:ff"
  String suffixe = adresse.substring(12, 14) + adresse.substring(15, 17);
  suffixe.toUpperCase();
  snprintf(nomCarte, sizeof nomCarte, "STeaMi-%s", suffixe.c_str());
  Serial.print("Nom de la carte : ");
  Serial.println(nomCarte);

  BLE.setDeviceName(nomCarte);
  service.addCharacteristic(distanceCar);
  service.addCharacteristic(nomCar);
  BLE.addService(service);
  preparerAnnonce();
  BLE.setAdvertisingInterval(400);  // 400 x 0,625 ms = 250 ms
  BLE.setConnectable(true);
  BLE.advertise();
  demarrerMesure(mesureAnnonce, "Annonce", 250);
}

void loop() {
  static unsigned long dernierCapteur = 0, dernierAffichage = 0;
  BLE.poll();
  suivreConnexion();
  suivreMesure(mesureAnnonce);
  suivreMesure(mesureConnexion);

  // Capteur : la distance, chaque seconde, notifiée au central
  if (dernierCapteur == 0 || millis() - dernierCapteur >= 1000) {
    dernierCapteur = millis();
    dist = distance.read();
    uint8_t valeur[2] = {(uint8_t)(dist & 0xFF), (uint8_t)((dist >> 8) & 0xFF)};
    distanceCar.writeValue(valeur, 2);
  }

  // Boutons : A et B changent de client (MENU ne fait rien)
  if (boutons.wasPressed(SteamiButton::A) && nClients > 0) {
    indexClient = (indexClient + 1) % nClients;
  }
  if (boutons.wasPressed(SteamiButton::B) && nClients > 0) {
    indexClient = (indexClient - 1 + nClients) % nClients;
  }

  // Écran, toutes les 0,1 s
  if (millis() - dernierAffichage >= 100) {
    dernierAffichage = millis();
    ecran.clear();
    ecran.title(nomCarte);
    if (nClients == 0) {
      ecran.text("Aucun appareil", SteamiAt::CENTER);
    } else {
      indexClient = ecran.menu(clients, nClients, indexClient);
    }
    ecran.text((String(dist) + "mm").c_str(), SteamiAt::S);
    ecran.show();
  }
}
