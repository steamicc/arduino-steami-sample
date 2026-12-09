// Dialogue BLE entre deux cartes, côté périphérique (le serveur GATT). La carte
// annonce son nom STeaMi-XXXX (fin de son adresse MAC) et met à disposition la
// distance mesurée par son capteur, en mm, en int16 petit-boutiste : lecture et
// notification chaque seconde. Le central qui se connecte écrit son nom
// (Client-XXXX) dans une seconde caractéristique. L'écran montre le nom de la
// carte, la distance et la liste des clients connectés (A et B pour la parcourir).
// À utiliser avec l'activité ble-steami-talk-central sur une autre carte.
//
// Portage du programme activites/ble-steami-talk-peripheral de micropython-steami-sample,
// avec les mêmes UUID et la même annonce, pour qu'un central MicroPython parle
// à un périphérique Arduino, et l'inverse :
//   - service 0x181A (Environmental Sensing), apparence 768 (thermomètre) ;
//   - caractéristique 0x2A6E (lecture, notification) : la distance ;
//   - caractéristique 12345678-1234-5678-1234-56789abcdef0 (écriture) : le nom du client.
// Comme l'original, la distance passe par l'UUID de la température 0x2A6E.
// Corrections de l'original : A et B ne font rien sans client (l'original
// s'arrêtait sur une division par zéro), un client parti sans avoir donné son
// nom ne retire plus rien de la liste, et la sélection reste dans la liste
// après une déconnexion. MENU ne fait rien, comme dans l'original.

#include <STM32duinoBLE.h>
#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiDistance.h>

const uint16_t INTERVALLE_ANNONCE = 400;  // 250 ms, en unités de 0,625 ms
const uint16_t APPARENCE_THERMOMETRE = 768;
const uint32_t DELAI_NOM_MS = 5000;       // le client a 5 s pour écrire son nom
const int MAX_CLIENTS = 4;

SteamiScreen ecran;
SteamiButtons boutons;
SteamiDistance capteur;

BLEService service("181A");
BLECharacteristic caracDistance("2A6E", BLERead | BLENotify, 2);
BLECharacteristic caracNom("12345678-1234-5678-1234-56789abcdef0", BLEWrite, 20);

char nom[12];                             // "STeaMi-XXXX"
int distance = 0;

// Clients connectés qui ont donné leur nom, avec leur adresse.
struct Client {
  char adresse[18];
  char nom[21];
};
Client clients[MAX_CLIENTS];
int nbClients = 0;
int indexClient = 0;

// Connexion en attente du nom du client.
bool attenteNom = false;
uint32_t debutConnexion = 0;
char adresseEnAttente[18];

// La pile BLE garde l'adresse de la trame, pas une copie : elle reste globale.
uint8_t trame[31];
BLEAdvertisingData annonce;

// "STeaMi-XXXX" : XXXX = les deux derniers octets de l'adresse MAC.
void nomDepuisMac(const char* prefixe, char* sortie, size_t taille) {
  String mac = BLE.address();             // "xx:xx:xx:xx:xx:xx"
  mac.toUpperCase();
  snprintf(sortie, taille, "%s-%c%c%c%c", prefixe, mac[12], mac[13], mac[15], mac[16]);
}

// La trame d'aioble.advertise : drapeaux, nom, service 0x181A, apparence.
int construireTrame() {
  int n = 0;
  trame[n++] = 2;                         // drapeaux
  trame[n++] = 0x01;
  trame[n++] = 0x06;
  int l = strlen(nom);                    // nom complet
  trame[n++] = l + 1;
  trame[n++] = 0x09;
  memcpy(trame + n, nom, l);
  n += l;
  trame[n++] = 3;                         // liste complète des services de 16 bits
  trame[n++] = 0x03;
  trame[n++] = 0x1A;
  trame[n++] = 0x18;
  trame[n++] = 3;                         // apparence, en petit-boutiste
  trame[n++] = 0x19;
  trame[n++] = APPARENCE_THERMOMETRE & 0xFF;
  trame[n++] = APPARENCE_THERMOMETRE >> 8;
  return n;
}

void copier(char* destination, size_t taille, const char* source) {
  strncpy(destination, source, taille - 1);
  destination[taille - 1] = '\0';
}

void surConnexion(BLEDevice central) {
  Serial.print("Connexion de ");
  Serial.println(central.address());
  attenteNom = true;
  debutConnexion = millis();
  copier(adresseEnAttente, sizeof adresseEnAttente, central.address().c_str());
}

void surEcriture(BLEDevice central, BLECharacteristic caracteristique) {
  if (!attenteNom || nbClients >= MAX_CLIENTS) return;
  attenteNom = false;
  char recu[21];
  int n = min(caracteristique.valueLength(), (int)sizeof recu - 1);
  memcpy(recu, caracteristique.value(), n);
  recu[n] = '\0';
  Client& c = clients[nbClients++];
  copier(c.adresse, sizeof c.adresse, central.address().c_str());
  copier(c.nom, sizeof c.nom, recu);
  Serial.print("Nom du client reçu : ");
  Serial.println(recu);
}

void surDeconnexion(BLEDevice central) {
  String adresse = central.address();
  if (attenteNom && adresse == adresseEnAttente) attenteNom = false;
  for (int i = 0; i < nbClients; i++) {
    if (adresse == clients[i].adresse) {
      for (int j = i + 1; j < nbClients; j++) clients[j - 1] = clients[j];
      nbClients--;
      break;
    }
  }
  if (indexClient >= nbClients) indexClient = 0;
}

// Liste des clients sans le préfixe commun : sur 240 px, "> Client-XXXX" serait coupé.
void afficherClients() {
  if (nbClients == 0) {
    ecran.text("Aucun appareil", SteamiAt::CENTER);
    return;
  }
  const char* noms[MAX_CLIENTS];
  for (int i = 0; i < nbClients; i++) {
    const char* n = clients[i].nom;
    noms[i] = strncmp(n, "Client-", 7) == 0 ? n + 7 : n;
  }
  ecran.menu(noms, nbClients, indexClient);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();                          // en premier : l'image de l'écran demande beaucoup de RAM
  boutons.begin();
  capteur.begin();
  if (!BLE.begin()) {
    Serial.println("BLE indisponible : vérifier la pile radio de la carte");
  }
  nomDepuisMac("STeaMi", nom, sizeof nom);
  Serial.print("Nom de la carte : ");
  Serial.println(nom);

  BLE.setDeviceName(nom);
  BLE.setAppearance(APPARENCE_THERMOMETRE);
  service.addCharacteristic(caracDistance);
  service.addCharacteristic(caracNom);
  BLE.addService(service);
  BLE.setEventHandler(BLEConnected, surConnexion);
  BLE.setEventHandler(BLEDisconnected, surDeconnexion);
  caracNom.setEventHandler(BLEWritten, surEcriture);

  annonce.setRawData(trame, construireTrame());
  BLE.setAdvertisingData(annonce);
  BLE.setConnectable(true);
  BLE.setAdvertisingInterval(INTERVALLE_ANNONCE);
  BLE.advertise();                        // reprend tout seul après chaque déconnexion
}

void loop() {
  static uint32_t dernierCapteur = 0, dernierEcran = 0;
  static bool premier = true;
  BLE.poll();

  if (attenteNom && millis() - debutConnexion >= DELAI_NOM_MS) {
    attenteNom = false;
    Serial.println("Aucun nom de client reçu.");
  }

  // Distance chaque seconde, notifiée aux clients abonnés.
  if (premier || millis() - dernierCapteur >= 1000) {
    dernierCapteur = millis();
    distance = capteur.read();            // en mm ; -1 sans mesure
    int16_t brute = (int16_t)distance;
    uint8_t valeur[2] = {(uint8_t)(brute & 0xFF), (uint8_t)((uint16_t)brute >> 8)};
    caracDistance.writeValue(valeur, 2);
  }

  if (nbClients > 0) {
    if (boutons.wasPressed(SteamiButton::A)) indexClient = (indexClient + 1) % nbClients;
    if (boutons.wasPressed(SteamiButton::B)) indexClient = (indexClient + nbClients - 1) % nbClients;
  } else {
    boutons.wasPressed(SteamiButton::A);  // un appui sans client est oublié
    boutons.wasPressed(SteamiButton::B);
  }

  if (premier || millis() - dernierEcran >= 100) {
    dernierEcran = millis();
    char ligne[12];
    snprintf(ligne, sizeof ligne, "%dmm", distance);
    ecran.clear();
    ecran.text(nom, SteamiAt::N);
    ecran.text(ligne, SteamiAt::S);
    afficherClients();
    ecran.show();
  }
  premier = false;
}
