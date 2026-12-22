// Réseau de cartes qui partagent leur distance : chaque carte mesure une
// distance avec son capteur, l'annonce en BLE sous le nom STeaMi-XXXX (fin de
// son adresse MAC), écoute les autres cartes STeaMi et affiche sa distance et
// celles des 4 cartes entendues le plus récemment.
//
// Portage du programme activites/ble-steami-adv de micropython-steami-sample. La carte
// alterne, comme l'original : 200 à 711 ms d'écoute, au hasard, 250 ms de pause,
// 200 ms d'annonce (non connectable), 200 ms de pause. Sans ce hasard, deux
// cartes démarrées ensemble annonceraient en même temps et pourraient ne
// jamais s'entendre. La trame est la même pour que
// les cartes MicroPython et Arduino se comprennent : le nom complet, puis des
// données fabricant de 2 octets, la distance en mm en int16 petit-boutiste,
// sans identifiant de fabricant (-1 quand le capteur ne voit rien).
// Correction de l'original : la distance est en mm (la console disait cm).
// Les cartes entendues sont gardées dans une table de 8 places : la plus
// ancienne laisse sa place à une nouvelle.

#include <STM32duinoBLE.h>
#include <SteamiScreen.h>
#include <SteamiDistance.h>
#include <utility/HCI.h>

const uint32_t DUREE_ECOUTE_MS = 200;     // au moins, plus un temps au hasard sous ALEA_MS
const uint32_t ALEA_MS = 512;
const uint32_t DUREE_ANNONCE_MS = 200;
// 30 ms, en unités de 0,625 ms : plusieurs annonces par cycle, car certaines se perdent.
const uint16_t INTERVALLE_ANNONCE = 48;
const int MAX_CARTES = 8;
const int CARTES_AFFICHEES = 4;

SteamiScreen ecran;
SteamiDistance capteur;

char nom[12];                             // "STeaMi-XXXX"
int distanceLocale = 0;

struct Carte {
  bool utilisee;
  char nom[21];
  int distance;
  uint32_t vue;
};
Carte cartes[MAX_CARTES];

// La pile BLE garde l'adresse de la trame, pas une copie : elle reste globale.
uint8_t trame[31];
BLEAdvertisingData annonce;

// Étapes du cycle radio.
enum Etape { ECOUTE, PAUSE_ECOUTE, ANNONCE, PAUSE_ANNONCE };
Etape etape = PAUSE_ANNONCE;
uint32_t debutEtape = 0;
uint32_t dureeEtape = 0;

// Graine du hasard, tirée par la puce radio (HCI LE Rand) : sans elle, random() donne la
// même suite sur toutes les cartes.
void semerHasard() {
  uint32_t r[2];
  randomSeed(HCI.leRand((uint8_t*)r) == 0 ? r[0] : micros());
}

// "STeaMi-XXXX" : XXXX = les deux derniers octets de l'adresse MAC.
void nomDepuisMac(const char* prefixe, char* sortie, size_t taille) {
  String mac = BLE.address();             // "xx:xx:xx:xx:xx:xx"
  mac.toUpperCase();
  snprintf(sortie, taille, "%s-%c%c%c%c", prefixe, mac[12], mac[13], mac[15], mac[16]);
}

// Nom complet, puis données fabricant (2 octets : la distance).
int construireTrame(int16_t distance) {
  int n = 0;
  int l = strlen(nom);
  trame[n++] = l + 1;
  trame[n++] = 0x09;
  memcpy(trame + n, nom, l);
  n += l;
  trame[n++] = 3;
  trame[n++] = 0xFF;
  trame[n++] = (uint16_t)distance & 0xFF;
  trame[n++] = (uint16_t)distance >> 8;
  return n;
}

// Les données fabricant de la trame (type 0xFF), nullptr s'il n'y en a pas.
const uint8_t* donneesFabricant(const uint8_t* t, int n, int& longueur) {
  int i = 0;
  while (i + 1 < n) {
    int l = t[i];
    if (l == 0 || i + 1 + l > n) break;
    if (t[i + 1] == 0xFF) {
      longueur = l - 1;
      return t + i + 2;
    }
    i += 1 + l;
  }
  return nullptr;
}

void noter(const char* nomCarte, int distance) {
  int place = -1, plusVieille = 0;
  for (int i = 0; i < MAX_CARTES; i++) {
    if (cartes[i].utilisee && strcmp(cartes[i].nom, nomCarte) == 0) { place = i; break; }
    if (!cartes[i].utilisee && place < 0) place = i;
    if (cartes[i].vue < cartes[plusVieille].vue) plusVieille = i;
  }
  if (place < 0) place = plusVieille;
  Carte& c = cartes[place];
  c.utilisee = true;
  strncpy(c.nom, nomCarte, sizeof c.nom - 1);
  c.nom[sizeof c.nom - 1] = '\0';
  c.distance = distance;
  c.vue = millis();
}

void ecouter() {
  BLEDevice d = BLE.available();
  while (d) {
    String nomCarte = d.hasLocalName() ? d.localName() : String("");
    if (nomCarte.startsWith("STeaMi") && nomCarte != nom) {
      uint8_t t[62];                      // annonce et réponse de scan
      int n = d.advertisementData(t, sizeof t);
      int longueur = 0;
      const uint8_t* donnees = donneesFabricant(t, n, longueur);
      if (donnees && longueur == 2) {
        int16_t distance = (int16_t)(donnees[0] | (donnees[1] << 8));
        noter(nomCarte.c_str(), distance);
        Serial.print("Reçu de ");
        Serial.print(nomCarte);
        Serial.print(" : ");
        Serial.print(distance);
        Serial.println(" mm");
      }
    }
    d = BLE.available();
  }
}

void passerA(Etape e, uint32_t duree) {
  etape = e;
  debutEtape = millis();
  dureeEtape = duree;
}

// Le cycle radio : écoute, pause, annonce, pause.
void radio() {
  if (etape == ECOUTE) ecouter();
  if (millis() - debutEtape < dureeEtape) return;
  switch (etape) {
    case PAUSE_ANNONCE:
      Serial.println("Tâche BLE : début du scan...");
      BLE.scan(true);
      Serial.println("Tâche BLE : scan en cours...");
      passerA(ECOUTE, DUREE_ECOUTE_MS + random(ALEA_MS));
      break;
    case ECOUTE:
      BLE.stopScan();
      passerA(PAUSE_ECOUTE, DUREE_ECOUTE_MS + 50);
      break;
    case PAUSE_ECOUTE:
      Serial.println("Tâche BLE : annonce en cours...");
      annonce.setRawData(trame, construireTrame((int16_t)distanceLocale));
      BLE.setAdvertisingData(annonce);
      BLE.advertise();
      passerA(ANNONCE, DUREE_ANNONCE_MS);
      break;
    case ANNONCE:
      BLE.stopAdvertise();
      Serial.println("Annonce expirée (non connectable).");
      passerA(PAUSE_ANNONCE, 200);
      break;
  }
}

// x qui centre un texte de cette longueur (8 px par caractère, sur 128 px comme sur 240 px).
int centrer(const char* gabarit) {
  return (ecran.width() - ecran.textWidth(gabarit)) / 2;
}

void dessiner() {
  ecran.clear();

  // Nom de la carte et distance locale
  ecran.text(nom, SteamiAt::N);
  char ligne[24];
  snprintf(ligne, sizeof ligne, "Moi : %d", distanceLocale);
  ecran.text(ligne, centrer("Moi : XXX"), 34 * ecran.width() / 128);  // y = u(34)

  // Les cartes entendues le plus récemment
  bool montree[MAX_CARTES] = {false};
  int y = 50 * ecran.width() / 128;       // u(50)
  int hauteurLigne = ecran.textHeight() + 2 * ecran.width() / 128;  // une ligne + u(2)
  for (int k = 0; k < CARTES_AFFICHEES; k++) {
    int recente = -1;
    for (int i = 0; i < MAX_CARTES; i++) {
      if (cartes[i].utilisee && !montree[i] && (recente < 0 || cartes[i].vue > cartes[recente].vue)) {
        recente = i;
      }
    }
    if (recente < 0) break;
    montree[recente] = true;
    const char* fin = cartes[recente].nom + max(0, (int)strlen(cartes[recente].nom) - 4);
    snprintf(ligne, sizeof ligne, "%s: %d", fin, cartes[recente].distance);
    ecran.text(ligne, centrer("XXXX: XXX"), y);
    y += hauteurLigne;
  }

  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();                          // en premier : l'image de l'écran demande beaucoup de RAM
  capteur.begin();
  if (!BLE.begin()) {
    Serial.println("BLE indisponible : vérifier la pile radio de la carte");
  }
  semerHasard();
  nomDepuisMac("STeaMi", nom, sizeof nom);
  Serial.print("Nom de la carte : ");
  Serial.println(nom);
  BLE.setConnectable(false);
  BLE.setAdvertisingInterval(INTERVALLE_ANNONCE);
}

void loop() {
  static uint32_t dernierCapteur = 0, dernierEcran = 0;
  static bool premier = true;
  radio();

  if (premier || millis() - dernierCapteur >= 1000) {
    dernierCapteur = millis();
    distanceLocale = capteur.read();      // en mm ; -1 sans mesure
  }

  // Une fois par seconde, comme la mesure : dessiner bloque la radio, et des
  // dessins plus fréquents effacent en partie le hasard de l'écoute.
  if (premier || millis() - dernierEcran >= 1000) {
    dernierEcran = millis();
    dessiner();
  }
  premier = false;
}
