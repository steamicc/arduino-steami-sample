// Croquis de la page du wiki « Communiquer avec un téléphone (docs/software/arduino/explorer/radio/telephone.md) ».

// Thermomètre Bluetooth : la carte annonce le nom STeaMi-temp et le service
// standard Environmental Sensing (0x181A). Sa caractéristique Temperature
// (0x2A6E) contient la température en centièmes de degré, mise à jour chaque
// seconde. Une application de test Bluetooth (nRF Connect, LightBlue…) peut la
// lire ou s'y abonner.

#include <STM32duinoBLE.h>
#include <SteamiTemperature.h>

// Service et caractéristique définis par le Bluetooth SIG
BLEService service("181A");                                          // Environmental Sensing
BLEShortCharacteristic caracteristique("2A6E", BLERead | BLENotify);  // Temperature

SteamiTemperature temperature;  // BME280 sur V1c, WSEN-HIDS ou WSEN-PADS sur V1a/V1b
unsigned long derniereMesure = 0;

void connexion(BLEDevice appareil) {
  Serial.print("Connexion de ");
  Serial.println(appareil.address());
}

void deconnexion(BLEDevice appareil) {
  Serial.println("Déconnexion");
}

void setup() {
  Serial.begin(115200);
  if (!BLE.begin()) {
    Serial.println("Bluetooth indisponible : vérifier la pile radio");
    while (true) {
    }
  }

  BLE.setLocalName("STeaMi-temp");
  BLE.setAdvertisedService(service);
  service.addCharacteristic(caracteristique);
  BLE.addService(service);
  BLE.setEventHandler(BLEConnected, connexion);
  BLE.setEventHandler(BLEDisconnected, deconnexion);

  BLE.setAdvertisingInterval(400);  // 400 × 0,625 ms : une annonce toutes les 250 ms
  BLE.advertise();                  // l'annonce reprend seule après une déconnexion
  Serial.println("Annonce de STeaMi-temp");
}

void loop() {
  BLE.poll();  // traite les échanges Bluetooth

  if (millis() - derniereMesure >= 1000) {
    derniereMesure = millis();
    float t = temperature.read();
    if (!isnan(t)) {  // NAN si le capteur ne répond pas
      // Entier signé de 16 bits, en centièmes de degré
      caracteristique.writeValue((short)lroundf(t * 100));
      Serial.print("Température : ");
      Serial.print(t, 2);
      Serial.println(" °C");
    }
  }
}
