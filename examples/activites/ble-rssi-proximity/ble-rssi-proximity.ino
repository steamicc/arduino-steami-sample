// Détecteur de proximité BLE : deux cartes avec le même croquis. Tenir UP
// pendant le compte à rebours de 10 s du démarrage : la carte devient la
// balise « Beacon_M1 ». Sinon elle devient le scanner, qui moyenne le RSSI de
// la balise (2 mesures) et l'affiche en jauge de proximité de 0 à 100 %.
//
// Portage du programme activites/ble-rssi-proximity de micropython-steami-sample. La
// balise annonce la même trame (le nom seul, non connectable) : une balise
// MicroPython et un scanner Arduino se comprennent, et l'inverse. Beacon_M1
// est aussi la première balise des activités ble-hot-cold, ble-room-mapper et
// ble-trilateration : une seule carte balise sert à toutes.

#include <STM32duinoBLE.h>
#include <SteamiScreen.h>
#include <SteamiButtons.h>

const char NOM_BALISE[] = "Beacon_M1";

const uint16_t INTERVALLE_ANNONCE = 80;   // 50 ms, en unités de 0,625 ms
const int RSSI_SAMPLES = 2;               // peu de mesures : réaction rapide
const int RSSI_MIN = -90;                 // dBm : loin
const int RSSI_MAX = -30;                 // dBm : tout près
const int MODE_SELECTION_S = 10;

SteamiScreen ecran;
SteamiButtons boutons;

int mesures[RSSI_SAMPLES];
int nbMesures = 0;
int rssiCourant = RSSI_MIN;
int compteurAffichage = 0;
bool balise = false;

// La pile BLE garde l'adresse de la trame, pas une copie : elle reste globale.
uint8_t trame[31];
BLEAdvertisingData annonce;

// Trame minimale : le nom complet seul.
void annoncerNom(const char* nom) {
  int l = strlen(nom);
  trame[0] = l + 1;
  trame[1] = 0x09;
  memcpy(trame + 2, nom, l);
  annonce.setRawData(trame, l + 2);
  BLE.setAdvertisingData(annonce);
  BLE.setConnectable(false);
  BLE.setAdvertisingInterval(INTERVALLE_ANNONCE);
  BLE.advertise();
}

// Proximité de 0 à 100 % (calcul en double, comme le flottant de Python).
int rssiVersProximite(int rssi) {
  int borne = max(RSSI_MIN, min(RSSI_MAX, rssi));
  return (int)((double)(borne - RSSI_MIN) / (RSSI_MAX - RSSI_MIN) * 100);
}

SteamiRgb couleurProximite(int proximite) {
  if (proximite > 70) return STEAMI_RED;
  if (proximite > 40) return STEAMI_LIGHT;
  return STEAMI_GRAY;
}

// Moyenne des RSSI_SAMPLES dernières mesures, arrondie vers le bas comme le // de Python.
int moyenneRssi(int rssi) {
  if (nbMesures == RSSI_SAMPLES) {
    for (int i = 1; i < RSSI_SAMPLES; i++) mesures[i - 1] = mesures[i];
    nbMesures--;
  }
  mesures[nbMesures++] = rssi;
  long somme = 0;
  for (int i = 0; i < nbMesures; i++) somme += mesures[i];
  return (int)floor((double)somme / nbMesures);
}

// Compte à rebours de 10 s : UP tenu à la fin d'une seconde choisit la balise.
bool choisirMode() {
  Serial.println("Tenir le bouton HAUT pour le mode BALISE, le relâcher pour le mode SCANNER.");
  for (int reste = MODE_SELECTION_S; reste > 0; reste--) {
    char ligne[8];
    snprintf(ligne, sizeof ligne, "%ds...", reste);
    ecran.clear();
    ecran.title("CHOIX MODE");
    ecran.subtitle("HAUT : BALISE", "sinon : SCANNER", ligne);
    ecran.show();
    delay(1000);
    if (boutons.isPressed(SteamiButton::UP)) {
      Serial.println("Bouton HAUT tenu -> mode BALISE");
      return true;
    }
  }
  Serial.println("Bouton HAUT relâché -> mode SCANNER");
  return false;
}

void ecranDemarrage(const char* titre) {
  ecran.clear();
  ecran.title(titre);
  ecran.subtitle("Démarrage...");
  ecran.show();
  delay(1000);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();                          // en premier : l'image de l'écran demande beaucoup de RAM
  boutons.begin();
  if (!BLE.begin()) {
    Serial.println("BLE indisponible : vérifier la pile radio de la carte");
  }
  balise = choisirMode();
  if (balise) {
    ecranDemarrage("MODE BALISE");
    Serial.print("Mode balise : annonce sous le nom ");
    Serial.println(NOM_BALISE);
    annoncerNom(NOM_BALISE);
  } else {
    ecranDemarrage("MODE SCANNER");
    BLE.scan(true);                       // avec les doublons : chaque annonce donne une mesure
  }
}

void loop() {
  static uint32_t dernierEcran = 0;
  if (balise) {
    BLE.poll();
    if (millis() - dernierEcran >= 1000) {
      dernierEcran = millis();
      ecran.clear();
      ecran.title("BALISE");
      ecran.subtitle(NOM_BALISE, "En émission");
      ecran.show();
    }
    return;
  }

  // Scanner : l'écran est redessiné toutes les 3 réceptions de la balise.
  BLEDevice d = BLE.available();
  while (d) {
    if (d.hasLocalName() && d.localName() == NOM_BALISE) {
      int rssi = d.rssi();
      rssiCourant = moyenneRssi(rssi);
      Serial.print("RSSI : ");
      Serial.print(rssi);
      Serial.print(" dBm, moyenne : ");
      Serial.print(rssiCourant);
      Serial.println(" dBm");
      if (++compteurAffichage >= 3) {
        compteurAffichage = 0;
        int proximite = rssiVersProximite(rssiCourant);
        char valeur[8], pourcent[8];
        snprintf(valeur, sizeof valeur, "%d", rssiCourant);
        snprintf(pourcent, sizeof pourcent, "%d%%", proximite);
        ecran.clear();
        ecran.title("PROXIMITÉ");
        ecran.gauge(proximite, 0, 100, couleurProximite(proximite));
        ecran.value(valeur, "dBm");
        ecran.subtitle(pourcent);
        ecran.show();
      }
    }
    d = BLE.available();
  }
}
