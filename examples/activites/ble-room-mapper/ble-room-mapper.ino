// Relevé du RSSI dans une salle : une carte scanner et 2 ou 3 cartes balises,
// toutes avec le même croquis. UP/DOWN parcourt le menu, RIGHT valide.
//   - BALISE : choisir Beacon_M1, M2 ou M3, puis la carte l'annonce ; LEFT revient au menu.
//   - SCANNER : la carte affiche le RSSI de chaque balise (--- si elle n'est plus
//     entendue depuis 3 s). On se déplace dans la salle et RIGHT enregistre un
//     point ; LEFT arrête. Les mesures vont dans le fichier RSSI_MAP.CSV de la
//     clé USB de la carte (DAPLink), au format point_id,beacon_name,rssi. Entrer
//     dans le mode SCANNER efface le relevé précédent ; quand la flash contient
//     déjà un fichier, le croquis demande avant (CONSERVER ou EFFACER) : copier
//     RSSI_MAP.CSV depuis la clé USB avant de commencer un nouveau relevé.
//
// Portage du programme activites/ble-room-mapper de micropython-steami-sample. Les balises
// annoncent la même trame (le nom seul, non connectable) : des balises
// MicroPython servent un scanner Arduino, et l'inverse.

#include <STM32duinoBLE.h>
#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiBoard.h>
#include <SteamiDaplinkBridge.h>
#include <SteamiDaplinkFlash.h>

const int NB_BALISES = 3;
const char* const NOMS_BALISES[NB_BALISES] = {"Beacon_M1", "Beacon_M2", "Beacon_M3"};

// Décalage du RSSI de chaque balise (dB, propre à vos cartes). Deux cartes à la
// même distance ne donnent pas toujours le même RSSI. Pour comparer les balises,
// coller le scanner contre chacune à tour de rôle, noter le RSSI affiché et
// ajouter le décalage qui les ramène à la même valeur.
const int RSSI_OFFSET[NB_BALISES] = {0, 0, 0};

const uint32_t RSSI_MAX_AGE_MS = 3000;    // une balise muette depuis 3 s n'est ni affichée ni enregistrée
const uint16_t INTERVALLE_ANNONCE = 80;   // 50 ms, en unités de 0,625 ms

SteamiScreen ecran;
SteamiButtons boutons;
SteamiDaplinkBridge pont(Steami.wire());
SteamiDaplinkFlash fichier(pont);
bool daplinkPresent = false;              // le pont DAPLink répond

int rssiBalise[NB_BALISES];
uint32_t vueBalise[NB_BALISES];
bool entendue[NB_BALISES];
int pointId = 0;

// La pile BLE garde l'adresse de la trame, pas une copie : elle reste globale.
uint8_t trame[31];
BLEAdvertisingData annonce;

// =============================================================================
// Aides
// =============================================================================

bool appuye(SteamiButton b) {
  return boutons.isPressed(b);
}

void attendreRelache(SteamiButton b) {
  while (appuye(b)) {
    ecouter();                            // le scan continue pendant l'appui
    delay(20);
  }
}

// La balise i a été entendue depuis moins de RSSI_MAX_AGE_MS.
bool fraiche(int i) {
  return entendue[i] && millis() - vueBalise[i] < RSSI_MAX_AGE_MS;
}

// Attente pendant laquelle le scan continue.
void attendre(uint32_t ms) {
  uint32_t debut = millis();
  while (millis() - debut < ms) {
    ecouter();
    delay(5);
  }
}

// Menu du D-PAD : renvoie l'indice choisi.
int choisir(const char* titre, const char* const* elements, int n) {
  int choix = 0;
  while (true) {
    ecran.clear();
    ecran.title(titre);
    ecran.menu(elements, n, choix);
    ecran.subtitle("HAUT/BAS : choix", "DROITE : OK");
    ecran.show();

    delay(150);
    if (appuye(SteamiButton::UP)) {
      attendreRelache(SteamiButton::UP);
      choix = (choix + n - 1) % n;
    } else if (appuye(SteamiButton::DOWN)) {
      attendreRelache(SteamiButton::DOWN);
      choix = (choix + 1) % n;
    } else if (appuye(SteamiButton::RIGHT)) {
      attendreRelache(SteamiButton::RIGHT);
      return choix;
    }
  }
}

// =============================================================================
// Mode balise
// =============================================================================

void balise(const char* nom) {
  int l = strlen(nom);                    // trame minimale : le nom complet seul
  trame[0] = l + 1;
  trame[1] = 0x09;
  memcpy(trame + 2, nom, l);
  annonce.setRawData(trame, l + 2);
  BLE.setAdvertisingData(annonce);
  BLE.setConnectable(false);
  BLE.setAdvertisingInterval(INTERVALLE_ANNONCE);
  BLE.advertise();
  Serial.print("Mode balise : annonce sous le nom ");
  Serial.println(nom);

  uint32_t dernierEcran = 0;
  bool premier = true;
  while (true) {
    BLE.poll();
    if (premier || millis() - dernierEcran >= 1000) {
      premier = false;
      dernierEcran = millis();
      ecran.clear();
      ecran.title("BALISE");
      ecran.subtitle(nom, "En émission", "GAUCHE : menu");
      ecran.show();
    }
    if (appuye(SteamiButton::LEFT)) {
      attendreRelache(SteamiButton::LEFT);
      break;
    }
    delay(100);
  }
  BLE.stopAdvertise();
}

// =============================================================================
// Mode scanner
// =============================================================================

// Note le RSSI (décalage compris) de chaque balise entendue.
void ecouter() {
  BLEDevice d = BLE.available();
  while (d) {
    if (d.hasLocalName()) {
      String nom = d.localName();
      for (int i = 0; i < NB_BALISES; i++) {
        if (nom == NOMS_BALISES[i]) {
          rssiBalise[i] = d.rssi() + RSSI_OFFSET[i];
          vueBalise[i] = millis();
          entendue[i] = true;
        }
      }
    }
    d = BLE.available();
  }
}

// Enregistre un point : une ligne par balise entendue récemment.
void enregistrer() {
  int n = 0;
  for (int i = 0; i < NB_BALISES; i++) {
    if (fraiche(i)) n++;
  }
  if (n == 0) return;
  pointId++;
  for (int i = 0; i < NB_BALISES; i++) {
    if (!fraiche(i)) continue;
    char ligne[32];
    snprintf(ligne, sizeof ligne, "%d,%s,%d", pointId, NOMS_BALISES[i], rssiBalise[i]);
    fichier.writeLine(ligne);
    Serial.println(ligne);
  }
  char titre[16], nombre[16];
  snprintf(titre, sizeof titre, "Point %d OK", pointId);
  snprintf(nombre, sizeof nombre, "%d balises", n);
  ecran.clear();
  ecran.title(titre);
  ecran.subtitle(nombre, "DROITE : suite", "GAUCHE : arrêt");
  ecran.show();
  attendre(800);
}

void dessinerScanner() {
  ecran.clear();
  ecran.title("RELEVÉ RSSI");
  int y = 40 * ecran.width() / 128;       // u(40) : 40 px de l'écran de 128 px
  int hauteurLigne = ecran.textHeight() + 6 * ecran.width() / 128;  // une ligne + u(6)
  for (int i = 0; i < NB_BALISES; i++) {
    char ligne[20];
    const char* court = NOMS_BALISES[i] + strlen(NOMS_BALISES[i]) - 2;  // "M1"
    if (fraiche(i)) {
      snprintf(ligne, sizeof ligne, "%s: %d dBm", court, rssiBalise[i]);
    } else {
      snprintf(ligne, sizeof ligne, "%s: --- dBm", court);
    }
    int x = (ecran.width() - ecran.textWidth(ligne)) / 2;
    ecran.text(ligne, x, y, STEAMI_LIGHT);
    y += hauteurLigne;
  }
  char numero[8];
  snprintf(numero, sizeof numero, "#%d", pointId);
  ecran.subtitle(numero, "D:noter G:fin");
  ecran.show();
}

// Vrai quand la flash contient déjà un fichier. Une flash effacée se lit 0xFF :
// read() s'arrête au premier 0xFF et renvoie 0 octet ; tout autre contenu est un
// fichier (un relevé précédent ou un autre) que la nouvelle session détruirait.
bool flashNonVide() {
  uint8_t premier;
  return daplinkPresent && fichier.read(&premier, 1) > 0;
}

void scanner() {
  fichier.setFilename("RSSI_MAP", "CSV");
  fichier.clearFlash();
  fichier.writeLine("point_id,beacon_name,rssi");

  ecran.clear();
  ecran.title("RELEVÉ RSSI");
  ecran.subtitle("DROITE : noter", "GAUCHE : arrêt");
  ecran.show();
  delay(500);

  BLE.scan(true);                         // avec les doublons : chaque annonce donne une mesure
  uint32_t dernier = 0;
  while (true) {
    ecouter();
    if (millis() - dernier < 200) continue;
    dernier = millis();
    if (appuye(SteamiButton::RIGHT)) {
      attendreRelache(SteamiButton::RIGHT);
      enregistrer();
    } else if (appuye(SteamiButton::LEFT)) {
      attendreRelache(SteamiButton::LEFT);
      break;
    } else {
      dessinerScanner();
    }
  }
  BLE.stopScan();
}

// =============================================================================
// Programme principal
// =============================================================================

void setup() {
  Serial.begin(115200);
  ecran.begin();                          // en premier : l'image de l'écran demande beaucoup de RAM
  boutons.begin();
  daplinkPresent = fichier.begin();
  if (!daplinkPresent) {
    Serial.println("DAPLink absent : les points ne seront pas enregistrés");
  }
  if (!BLE.begin()) {
    Serial.println("BLE indisponible : vérifier la pile radio de la carte");
  }
}

void loop() {
  for (int i = 0; i < NB_BALISES; i++) entendue[i] = false;
  pointId = 0;

  const char* const MODES[] = {"SCANNER", "BALISE"};
  if (choisir("CHOIX MODE", MODES, 2) == 1) {
    const char* nom = NOMS_BALISES[choisir("CHOIX BALISE", NOMS_BALISES, NB_BALISES)];
    ecran.clear();
    ecran.title("BALISE");
    ecran.subtitle(nom, "Démarrage...");
    ecran.show();
    delay(500);

    balise(nom);

    ecran.clear();                        // retour au menu après LEFT
    ecran.title("ARRÊTÉ");
    ecran.subtitle("Retour au menu");
    ecran.show();
    delay(1000);
  } else {
    // L'entrée dans le mode scanner efface le relevé précédent, après confirmation.
    const char* const CHOIX_FLASH[] = {"CONSERVER", "EFFACER"};
    if (flashNonVide() && choisir("FLASH NON VIDE", CHOIX_FLASH, 2) == 0) {
      return;                             // fichier gardé : retour au menu
    }
    scanner();

    char points[16];                      // résumé, puis retour au menu
    snprintf(points, sizeof points, "%d points", pointId);
    ecran.clear();
    ecran.title("ENREGISTRÉ !");
    ecran.subtitle(points, "RSSI_MAP.CSV", "DROITE : menu");
    ecran.show();
    while (!appuye(SteamiButton::RIGHT)) delay(100);
    attendreRelache(SteamiButton::RIGHT);
  }
}
