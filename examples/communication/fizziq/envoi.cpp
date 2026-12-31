#include "envoi.h"

#include <STM32duinoBLE.h>

const Grandeur TEMPERATURE = {1, "Tem", 1, "Température"};
const Grandeur PRESSION = {2, "Pre", 1, "Pression atm"};
const Grandeur HUMIDITE = {4, "Hum", 1, "Humidité"};
const Grandeur DISTANCE = {5, "Dis", 0, "Distance"};
// « Accélération absolue » dans FizziQ, abrégé pour tenir sur l'écran de la carte
const Grandeur ACCELERATION = {18, "Acc", 1, "Accélération"};
const Grandeur ANALOGIQUE = {31, "an", 1, "Analogique"};

static BLEService service("6E400001-B5A3-F393-E0A9-E50E24DCCA9E");
// Les mesures partent sur 6E400002, et non 6E400003 comme dans le service UART de Nordic.
static BLECharacteristic mesures("6E400002-B5A3-F393-E0A9-E50E24DCCA9E", BLENotify,
                                 1 + BLOCS_MAX * BLOC);
// FizziQ écrit ici des commandes : elles sont acceptées, puis ignorées.
static BLECharacteristic commandes("6E400003-B5A3-F393-E0A9-E50E24DCCA9E",
                                   BLEWrite | BLEWriteWithoutResponse, 20);

void nomAffiche(const Grandeur& grandeur, uint8_t canal, char* texte, size_t taille) {
  if (canal > 0) {
    snprintf(texte, taille, "%s (%d)", grandeur.nom, canal);
  } else {
    snprintf(texte, taille, "%s", grandeur.nom);
  }
}

bool Envoi::begin(const char* nom) {
  if (!BLE.begin()) {
    return false;
  }
  static char complet[29];  // la place du nom dans une annonce Bluetooth
  snprintf(complet, sizeof(complet), "FizziQ Arduino -%s", nom);  // jamais « radio » dedans
  BLE.setLocalName(complet);
  BLE.setAdvertisedService(service);
  service.addCharacteristic(mesures);
  service.addCharacteristic(commandes);
  BLE.addService(service);
  BLE.setAdvertisingInterval(160);  // 160 × 0,625 ms : une annonce toutes les 100 ms
  BLE.advertise();                  // l'annonce reprend seule après une déconnexion
  _radio = true;
  return true;
}

void Envoi::poll() {
  if (!_radio) {
    return;
  }
  BLE.poll();
  bool connecte = BLE.connected();
  if (connecte && !_connecte) {
    _parEnvoi = BLOCS_MAX;  // un autre appareil accepte peut-être des envois plus longs
  }
  _connecte = connecte;
}

void Envoi::envoyer(const Grandeur& grandeur, float valeur, uint8_t canal) {
  uint32_t temps = millis() % 1000000000;
  Serial.print("FZ");
  Serial.print(canal);
  Serial.print(':');
  Serial.print(grandeur.code);
  Serial.print(':');
  Serial.print(valeur, grandeur.decimales);
  Serial.print(':');
  Serial.println(temps);

  if (!_connecte) {
    return;
  }
  if (_nombre == ATTENTE_MAX) {
    expedier();
  }
  // Canal, grandeur, valeur (float32) et temps (uint32), petit-boutistes comme la carte
  uint8_t* bloc = _blocs[_nombre++];
  bloc[0] = canal;
  bloc[1] = grandeur.numero;
  memcpy(bloc + 2, &valeur, 4);
  memcpy(bloc + 6, &temps, 4);
}

void Envoi::expedier() {
  int faits = 0;
  while (faits < _nombre && _connecte && mesures.subscribed()) {
    int n = min(_nombre - faits, _parEnvoi);
    uint8_t trame[1 + BLOCS_MAX * BLOC];
    trame[0] = '&';
    memcpy(trame + 1, _blocs[faits], n * BLOC);
    // La bibliothèque coupe un envoi trop long pour l'appareil relié, et rend le nombre
    // d'octets partis. FizziQ ignore le bloc coupé : le renvoyer entier, et retenir combien
    // de blocs passent. Au minimum prévu par le Bluetooth, 20 octets, il en passe un.
    int entiers = (mesures.writeValue(trame, 1 + n * BLOC) - 1) / BLOC;
    if (entiers < 1) {
      break;  // déconnexion : ces mesures sont perdues
    }
    if (entiers < n) {
      _parEnvoi = entiers;
    }
    faits += entiers;
  }
  _nombre = 0;
}
