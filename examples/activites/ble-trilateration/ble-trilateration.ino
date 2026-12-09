// Positionnement en intérieur par trilatération BLE : 3 cartes balises fixes
// et une carte mobile, toutes avec le même croquis. UP/DOWN parcourt le menu,
// RIGHT valide.
//   - BALISE : choisir Beacon_M1, M2 ou M3, puis la carte l'annonce ; LEFT revient au menu.
//   - MOBILE : la carte écoute les 3 balises, moyenne leur RSSI (8 mesures), le
//     convertit en distance, calcule sa position et la dessine sur un plan
//     (balises en carrés, position en point, distances en bas) ; LEFT revient au menu.
//
// Modèle de propagation (par balise) : d = 10 ^ ((RSSI_ref - RSSI) / (10 * n))
//   RSSI_ref : RSSI mesuré à 1 m ;
//   n : exposant d'affaiblissement, tiré des RSSI à 1 m et à 2 m :
//       n = (RSSI_ref - RSSI_2m) / (10 * log10(2))
//
// Étalonnage : mesurer avec la carte mobile elle-même (elle écrit chaque seconde
// le RSSI moyen de chaque balise sur le port série) : un autre récepteur, comme
// un téléphone, ne donne pas le même RSSI. Les valeurs ci-dessous viennent de la
// salle où l'exemple a été écrit et sont à mesurer de nouveau :
//   Balise   RSSI à 1 m   RSSI à 2 m   n
//   M1       -75          -87          3,99
//   M2       -75          -88          4,32
//   M3       -80          -88          2,66
// Positions des balises (cm, mesurées sur place, à adapter à la salle) :
//   M1 = (0, 0), M2 = (420, 0), M3 = (330, 278)
//
// Portage du programme activites/ble-trilateration de micropython-steami-sample. Les
// balises annoncent la même trame (le nom seul, non connectable) : des balises
// MicroPython servent une carte mobile Arduino, et l'inverse.

#include <STM32duinoBLE.h>
#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <math.h>

const int NB_BALISES = 3;
const char* const NOMS_BALISES[NB_BALISES] = {"Beacon_M1", "Beacon_M2", "Beacon_M3"};

// Positions des balises en cm (mesurées sur place).
const int POSITION_X[NB_BALISES] = {0, 420, 330};
const int POSITION_Y[NB_BALISES] = {0, 0, 278};

// Centre du triangle (cm), en division entière comme le // de Python (positions positives).
const int CENTRE_X = (0 + 420 + 330) / 3;
const int CENTRE_Y = (0 + 0 + 278) / 3;

const uint32_t RSSI_MAX_AGE_MS = 3000;    // une balise muette depuis 3 s est ignorée

// Étalonnage (mesuré sur place) : RSSI à 1 m et exposant n.
const int RSSI_REF[NB_BALISES] = {-75, -75, -80};
const double PATH_LOSS_N[NB_BALISES] = {3.99, 4.32, 2.66};

const double MAX_DIST_CM = 430;           // un peu plus que la plus grande distance réelle (420 cm de M1 à M2)
const double MAX_VALID_DIST_CM = 550;     // position rejetée si elle est plus loin du centre
const int RSSI_SAMPLES = 8;               // moyenne glissante du RSSI
const double ALPHA = 0.15;                // lissage de la position : 0 = maximal, 1 = aucun
const double MIN_MOVE_CM = 15;            // déplacement affiché ignoré en dessous

const uint16_t INTERVALLE_ANNONCE = 80;   // 50 ms, en unités de 0,625 ms

// Espace réel représenté (cm).
const double SPACE_W = 450;
const double SPACE_H = 310;

SteamiScreen ecran;
SteamiButtons boutons;

// Plan à l'écran (pixels), en unités de l'écran de 128 px ramenées à l'écran réel dans setup().
int mapX, mapY, mapW, mapH;

// === État partagé ===
int historique[NB_BALISES][RSSI_SAMPLES];
int nbHistorique[NB_BALISES];
int rssiBalise[NB_BALISES];
uint32_t vueBalise[NB_BALISES];
bool entendue[NB_BALISES];
bool positionAffichee = false;            // estimated_pos de la version MicroPython
double afficheeX, afficheeY;
bool positionFiltree = false;             // filtered_pos
double filtreeX, filtreeY;

// La pile BLE garde l'adresse de la trame, pas une copie : elle reste globale.
uint8_t trame[31];
BLEAdvertisingData annonce;

// =============================================================================
// Aides
// =============================================================================

// Une longueur de l'écran de 128 px ramenée à l'écran réel.
int u(int v) {
  return v * ecran.width() / 128;
}

bool appuye(SteamiButton b) {
  return boutons.isPressed(b);
}

void attendreRelache(SteamiButton b) {
  while (appuye(b)) {
    ecouter();                            // le scan continue pendant l'appui
    delay(20);
  }
}

bool fraiche(int i) {
  return entendue[i] && millis() - vueBalise[i] < RSSI_MAX_AGE_MS;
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

// Distance en cm d'après le RSSI, bornée à MAX_DIST_CM.
double rssiVersDistance(int rssi, int i) {
  double dM = pow(10, (RSSI_REF[i] - rssi) / (10 * PATH_LOSS_N[i]));
  return min(dM * 100, MAX_DIST_CM);
}

// Moyenne glissante, arrondie vers le bas comme le // de Python.
int lisserRssi(int i, int rssi) {
  if (nbHistorique[i] == RSSI_SAMPLES) {
    for (int j = 1; j < RSSI_SAMPLES; j++) historique[i][j - 1] = historique[i][j];
    nbHistorique[i]--;
  }
  historique[i][nbHistorique[i]++] = rssi;
  long somme = 0;
  for (int j = 0; j < nbHistorique[i]; j++) somme += historique[i][j];
  return (int)floor((double)somme / nbHistorique[i]);
}

// Position (x, y) en cm par les moindres carrés à partir des 3 distances ;
// faux si le calcul échoue ou si la position est trop loin du centre.
bool trilaterer(const double r[NB_BALISES], double& x, double& y) {
  double x1 = POSITION_X[0], y1 = POSITION_Y[0];
  double x2 = POSITION_X[1], y2 = POSITION_Y[1];
  double x3 = POSITION_X[2], y3 = POSITION_Y[2];

  double A = 2 * (x2 - x1);
  double B = 2 * (y2 - y1);
  double C = r[0] * r[0] - r[1] * r[1] - x1 * x1 + x2 * x2 - y1 * y1 + y2 * y2;
  double D = 2 * (x3 - x1);
  double E = 2 * (y3 - y1);
  double F = r[0] * r[0] - r[2] * r[2] - x1 * x1 + x3 * x3 - y1 * y1 + y3 * y3;

  double denominateur = A * E - B * D;
  if (fabs(denominateur) < 1e-6) return false;

  x = (C * E - F * B) / denominateur;
  y = (A * F - D * C) / denominateur;

  double dx = x - CENTRE_X, dy = y - CENTRE_Y;
  return sqrt(dx * dx + dy * dy) <= MAX_VALID_DIST_CM;
}

// Lisse la position, puis ignore les déplacements de moins de MIN_MOVE_CM.
// La moyenne exponentielle (position filtrée) suit chaque nouvelle position ;
// la bande morte ne s'applique qu'à la position affichée : un déplacement lent
// mais régulier s'accumule jusqu'à dépasser MIN_MOVE_CM, puis le point suit.
void filtrer(double x, double y) {
  if (!positionFiltree) {
    positionFiltree = true;
    filtreeX = x;
    filtreeY = y;
  } else {
    filtreeX = ALPHA * x + (1 - ALPHA) * filtreeX;
    filtreeY = ALPHA * y + (1 - ALPHA) * filtreeY;
    if (positionAffichee) {
      double dx = filtreeX - afficheeX, dy = filtreeY - afficheeY;
      if (sqrt(dx * dx + dy * dy) < MIN_MOVE_CM) return;  // le point ne bouge pas
    }
  }
  positionAffichee = true;
  afficheeX = filtreeX;
  afficheeY = filtreeY;
}

// Coordonnées réelles (cm) vers les pixels du plan.
void versEcran(double x, double y, int& px, int& py) {
  px = mapX + (int)(x / SPACE_W * mapW);
  py = mapY + mapH - (int)(y / SPACE_H * mapH);
  px = max(mapX, min(mapX + mapW, px));
  py = max(mapY, min(mapY + mapH, py));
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
// Mode mobile
// =============================================================================

// Note le RSSI lissé de chaque balise entendue.
void ecouter() {
  BLEDevice d = BLE.available();
  while (d) {
    if (d.hasLocalName()) {
      String nom = d.localName();
      for (int i = 0; i < NB_BALISES; i++) {
        if (nom == NOMS_BALISES[i]) {
          rssiBalise[i] = lisserRssi(i, d.rssi());
          vueBalise[i] = millis();
          entendue[i] = true;
        }
      }
    }
    d = BLE.available();
  }
}

// Le RSSI moyen des balises entendues récemment, au format d'un dictionnaire Python.
void ecrireRssi() {
  Serial.print("RSSI: {");
  bool premier = true;
  for (int i = 0; i < NB_BALISES; i++) {
    if (!fraiche(i)) continue;
    if (!premier) Serial.print(", ");
    premier = false;
    Serial.print("'");
    Serial.print(NOMS_BALISES[i]);
    Serial.print("': ");
    Serial.print(rssiBalise[i]);
  }
  Serial.println("}");
}

void dessinerPlan(const bool connue[NB_BALISES], const double distance[NB_BALISES], int n) {
  ecran.clear();
  ecran.rect(mapX, mapY, mapW, mapH, STEAMI_DARK);

  // Balises et leurs noms
  for (int i = 0; i < NB_BALISES; i++) {
    int px, py;
    versEcran(POSITION_X[i], POSITION_Y[i], px, py);
    int demi = u(3);
    ecran.rect(px - demi, py - demi, 2 * demi, 2 * demi, STEAMI_LIGHT, true);
    const char* court = NOMS_BALISES[i] + strlen(NOMS_BALISES[i]) - 2;  // "M1"
    // Nom centré sur la balise, au-dessus (en dessous près du bord du haut)
    int lx = px - ecran.textWidth(court) / 2;
    int ecart = demi + u(3);
    int ly = py > mapY + u(20) ? py - ecart - ecran.textHeight() : py + ecart;
    ecran.text(court, lx, ly, STEAMI_GRAY);
  }

  // Position filtrée
  if (positionAffichee) {
    int px, py;
    versEcran(constrain(afficheeX, 0.0, SPACE_W), constrain(afficheeY, 0.0, SPACE_H), px, py);
    ecran.circle(px, py, u(3), STEAMI_WHITE, true);
  }

  // Distances en bas
  if (n > 0) {
    char lignes[NB_BALISES][16];
    const char* parts[NB_BALISES] = {nullptr, nullptr, nullptr};
    int k = 0;
    for (int i = 0; i < NB_BALISES; i++) {
      if (!connue[i]) continue;
      const char* court = NOMS_BALISES[i] + strlen(NOMS_BALISES[i]) - 2;
      snprintf(lignes[k], sizeof lignes[k], "%s:%dcm", court, (int)distance[i]);
      parts[k] = lignes[k];
      k++;
    }
    ecran.subtitle(parts[0], parts[1], parts[2]);
  } else {
    ecran.subtitle("Recherche...", "GAUCHE : menu");
  }
  ecran.show();
}

void mobile() {
  BLE.scan(true);                         // avec les doublons : chaque annonce donne une mesure
  uint32_t dernier = 0;
  int tours = 0;
  while (true) {
    ecouter();
    if (millis() - dernier < 200) continue;
    dernier = millis();

    if (appuye(SteamiButton::LEFT)) {
      attendreRelache(SteamiButton::LEFT);
      break;
    }

    // RSSI moyen des balises entendues récemment, écrit chaque seconde sur le
    // port série pour mesurer RSSI_REF et PATH_LOSS_N.
    if (++tours % 5 == 0) ecrireRssi();

    bool connue[NB_BALISES];
    double distance[NB_BALISES];
    int n = 0;
    for (int i = 0; i < NB_BALISES; i++) {
      connue[i] = fraiche(i);
      if (connue[i]) {
        distance[i] = rssiVersDistance(rssiBalise[i], i);
        n++;
      }
    }

    double x, y;
    if (n == 3 && trilaterer(distance, x, y)) filtrer(x, y);

    dessinerPlan(connue, distance, n);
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
  if (!BLE.begin()) {
    Serial.println("BLE indisponible : vérifier la pile radio de la carte");
  }
  mapX = u(28);
  mapY = u(14);
  mapW = u(72);
  mapH = u(72);
}

void loop() {
  for (int i = 0; i < NB_BALISES; i++) {
    entendue[i] = false;
    nbHistorique[i] = 0;
  }
  positionAffichee = false;
  positionFiltree = false;

  const char* const MODES[] = {"MOBILE", "BALISE"};
  if (choisir("CHOIX MODE", MODES, 2) == 1) {
    const char* nom = NOMS_BALISES[choisir("CHOIX BALISE", NOMS_BALISES, NB_BALISES)];
    ecran.clear();
    ecran.title("BALISE");
    ecran.subtitle(nom, "Démarrage...");
    ecran.show();
    delay(500);

    balise(nom);
  } else {
    ecran.clear();
    ecran.title("TRILATÉRATION");
    ecran.subtitle("Recherche...", "GAUCHE : menu");
    ecran.show();
    delay(500);

    mobile();
  }

  ecran.clear();                          // retour au menu après LEFT
  ecran.title("ARRÊTÉ");
  ecran.subtitle("Retour au menu");
  ecran.show();
  delay(1000);
}
