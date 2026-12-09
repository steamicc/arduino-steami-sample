// Chasse au trésor « chaud / froid » en BLE : deux cartes avec le même croquis.
// UP/DOWN choisit TRÉSOR (le trésor) ou CHERCHEUR (le chercheur), RIGHT valide ;
// LEFT revient au choix à tout moment.
//
// Le chercheur écoute la balise « Beacon_M1 » du trésor, traduit son RSSI en
// zone de proximité, l'affiche (jauge, visage) et bipe de plus en plus vite :
//   FROID   (  0 à 25 ) visage triste    1 bip lent toutes les 3 s    (440 Hz)
//   TIÈDE   ( 25 à 50 ) visage endormi   1 bip toutes les 1,2 s       (660 Hz)
//   CHAUD   ( 50 à 75 ) visage content   2 bips toutes les 500 ms     (880 Hz)
//   BRÛLANT ( 75 à 100] visage amoureux  3 bips rapides toutes les 150 ms (1200 Hz)
// Le RSSI est lissé par une moyenne exponentielle (EMA) ; une hystérésis de
// 8 % évite de changer de zone sans cesse près d'un seuil.
//
// Portage du programme activites/ble-hot-cold de micropython-steami-sample. Les tâches
// asyncio deviennent des étapes rythmées par millis() dans loop(), et le
// buzzer du timer PWM devient tone()/noTone() sur SPEAKER. La balise annonce
// la même trame que la version MicroPython (le nom seul, non connectable) :
// les deux versions jouent ensemble.

#include <STM32duinoBLE.h>
#include <SteamiScreen.h>
#include <SteamiButtons.h>

const char NOM_BALISE[] = "Beacon_M1";

// === Étalonnage ===
// Cartes à 1-2 cm l'une de l'autre : noter le RSSI -> RSSI_MAX
// Cartes à environ 5 m : noter le RSSI -> RSSI_MIN
const int RSSI_MIN = -80;                 // dBm : loin (froid)
const int RSSI_MAX = -30;                 // dBm : tout près (brûlant)
const float EMA_ALPHA = 0.4f;             // 0 = figé, 1 = pas de lissage

// === BLE et rythme ===
const uint16_t INTERVALLE_ANNONCE = 80;   // 50 ms, en unités de 0,625 ms
const uint32_t PERIODE_SIGNAL_MS = 200;   // vérification de la perte du signal
const uint32_t SIGNAL_TIMEOUT_MS = 3000;  // signal perdu après ce délai sans annonce
const uint32_t PERIODE_ECRAN_MS = 150;
const int MODE_SELECTION_S = 10;          // validation automatique du choix

// === Zones de proximité ===
const int ZONE_COLD = 25;
const int ZONE_WARM = 50;
const int ZONE_HOT = 75;
const int ZONE_HYSTERESIS = 8;            // il faut dépasser le seuil de 8 % pour changer de zone

struct Zone {
  const char* nom;
  SteamiRgb couleur;
  SteamiFace visage;
  int frequence;                          // Hz
  uint32_t duree;                         // ms, un bip
  int nombre;                             // bips par groupe
  uint32_t ecart;                         // ms entre deux bips du groupe
  uint32_t intervalle;                    // ms d'attente après le groupe
};

const Zone ZONES[] = {
  {"FROID",     STEAMI_BLUE,   SteamiFace::SAD,      440,  80, 1,  0, 3000},
  {"TIÈDE",     STEAMI_YELLOW, SteamiFace::SLEEPING, 660, 100, 1,  0, 1200},
  {"CHAUD",     STEAMI_RED,    SteamiFace::HAPPY,    880,  70, 2, 80,  500},
  {"BRÛLANT !", STEAMI_RED,    SteamiFace::LOVE,    1200,  55, 3, 50,  150},
};

const char* const MODES[] = {"TRÉSOR", "CHERCHEUR"};

SteamiScreen ecran;
SteamiButtons boutons;

// === État partagé ===
float rssiCourant = RSSI_MIN;             // RSSI lissé (EMA)
uint32_t derniereBalise = 0;
bool baliseVue = false;
bool premiereMesure = true;
int zone = 0;                             // 0 = FROID ... 3 = BRÛLANT

// La pile BLE garde l'adresse de la trame, pas une copie : elle reste globale.
uint8_t trame[31];
BLEAdvertisingData annonce;

// =============================================================================
// Boutons
// =============================================================================

// Le bouton du D-PAD enfoncé (UP, DOWN, LEFT puis RIGHT), NONE sinon.
SteamiButton lireBouton() {
  const SteamiButton dpad[] = {SteamiButton::UP, SteamiButton::DOWN, SteamiButton::LEFT,
                               SteamiButton::RIGHT};
  for (SteamiButton b : dpad) {
    if (boutons.isPressed(b)) return b;
  }
  return SteamiButton::NONE;
}

void attendreRelache() {
  while (lireBouton() != SteamiButton::NONE) delay(20);
}

// =============================================================================
// Buzzer : une machine à états, pour que l'écran et le BLE continuent pendant les bips
// =============================================================================

enum EtapeBip { BIP_DEBUT, BIP_SON, BIP_ECART, BIP_ATTENTE };
EtapeBip etapeBip = BIP_DEBUT;
uint32_t finEtape = 0;
int bipsRestants = 0;
int frequenceBip = 0;
uint32_t dureeBip = 0;
uint32_t ecartBip = 0;
uint32_t attenteBip = 0;
int zoneAttente = 0;
bool vueAttente = false;

bool ecoule(uint32_t fin) {
  return (int32_t)(millis() - fin) >= 0;
}

void buzzer() {
  switch (etapeBip) {
    case BIP_DEBUT:
      if (!baliseVue) {                   // recherche : un bip court et grave chaque seconde
        frequenceBip = 350;
        dureeBip = 50;
        ecartBip = 0;
        bipsRestants = 1;
        attenteBip = 1000;
      } else {
        const Zone& z = ZONES[zone];
        frequenceBip = z.frequence;
        dureeBip = z.duree;
        ecartBip = z.ecart;
        bipsRestants = z.nombre;
        attenteBip = z.intervalle;
      }
      tone(SPEAKER, frequenceBip);
      finEtape = millis() + dureeBip;
      etapeBip = BIP_SON;
      break;
    case BIP_SON:
      if (!ecoule(finEtape)) break;
      noTone(SPEAKER);
      if (--bipsRestants > 0) {
        finEtape = millis() + ecartBip;
        etapeBip = BIP_ECART;
      } else {
        // Attente coupée court par un changement de zone ou par la balise trouvée ou perdue.
        finEtape = millis() + attenteBip;
        zoneAttente = zone;
        vueAttente = baliseVue;
        etapeBip = BIP_ATTENTE;
      }
      break;
    case BIP_ECART:
      if (!ecoule(finEtape)) break;
      tone(SPEAKER, frequenceBip);
      finEtape = millis() + dureeBip;
      etapeBip = BIP_SON;
      break;
    case BIP_ATTENTE:
      if (ecoule(finEtape) || zone != zoneAttente || baliseVue != vueAttente) {
        etapeBip = BIP_DEBUT;
      }
      break;
  }
}

// =============================================================================
// Aides
// =============================================================================

// Proximité de 0 à 100 % (calcul en double, comme le flottant de Python).
int rssiVersProximite(float rssi) {
  double borne = max((double)RSSI_MIN, min((double)RSSI_MAX, (double)rssi));
  return (int)((borne - RSSI_MIN) / (RSSI_MAX - RSSI_MIN) * 100);
}

// Monte ou descend d'une seule zone à la fois, avec l'hystérésis.
void changerZone(int proximite) {
  const int seuils[] = {ZONE_COLD, ZONE_WARM, ZONE_HOT};
  if (zone < 3 && proximite >= seuils[zone] + ZONE_HYSTERESIS) {
    zone++;
  } else if (zone > 0 && proximite < seuils[zone - 1] - ZONE_HYSTERESIS) {
    zone--;
  }
}

// =============================================================================
// Choix du mode
// =============================================================================

void dessinerChoix(int choix, int reste) {
  char compte[8];
  snprintf(compte, sizeof compte, "%ds", reste);
  ecran.clear();
  ecran.title("CHOIX MODE");
  ecran.menu(MODES, choix);
  ecran.subtitle("H/B:choix", "D:OK", compte);
  ecran.show();
}

// Vrai pour TRÉSOR. Sans appui sur RIGHT, le choix est validé au bout de 10 s.
bool choisirMode() {
  int choix = 1;                          // CHERCHEUR par défaut
  SteamiButton precedent = SteamiButton::NONE;
  attendreRelache();                      // le bouton du mode précédent doit être relâché
  for (int reste = MODE_SELECTION_S; reste > 0; reste--) {
    dessinerChoix(choix, reste);
    for (int i = 0; i < 20; i++) {        // 20 x 50 ms = 1 s par seconde du compte à rebours
      SteamiButton b = lireBouton();
      if (b != precedent) {
        if (b == SteamiButton::UP) {
          choix = 0;
          dessinerChoix(choix, reste);
        } else if (b == SteamiButton::DOWN) {
          choix = 1;
          dessinerChoix(choix, reste);
        } else if (b == SteamiButton::RIGHT) {
          dessinerChoix(choix, 0);
          delay(300);
          return choix == 0;
        }
      }
      precedent = b;
      delay(50);
    }
  }
  return choix == 0;
}

// =============================================================================
// Sortie par LEFT
// =============================================================================

bool attenteSortie = true;                // les boutons doivent d'abord être relâchés
bool gaucheAppuye = false;                // LEFT appuyé, en attente du relâchement

// Vrai quand LEFT a été appuyé puis relâché. Sans attente : le mode continue
// (bips compris) tant que le bouton est tenu.
bool sortieDemandee() {
  SteamiButton b = lireBouton();
  if (attenteSortie) {
    attenteSortie = b != SteamiButton::NONE;
    return false;
  }
  if (gaucheAppuye) {
    gaucheAppuye = b != SteamiButton::NONE;
    return !gaucheAppuye;
  }
  gaucheAppuye = b == SteamiButton::LEFT;
  return false;
}

// =============================================================================
// Trésor (balise)
// =============================================================================

void lancerTresor() {
  ecran.clear();
  ecran.title("TRÉSOR");
  ecran.face(SteamiFace::LOVE, true);
  ecran.subtitle("Démarrage...");
  ecran.show();
  delay(800);

  int l = strlen(NOM_BALISE);             // trame minimale : le nom complet seul
  trame[0] = l + 1;
  trame[1] = 0x09;
  memcpy(trame + 2, NOM_BALISE, l);
  annonce.setRawData(trame, l + 2);
  BLE.setAdvertisingData(annonce);
  BLE.setConnectable(false);
  BLE.setAdvertisingInterval(INTERVALLE_ANNONCE);
  BLE.advertise();
  Serial.print("Mode trésor : annonce sous le nom ");
  Serial.println(NOM_BALISE);
}

// Faux quand le joueur revient au menu.
bool tresor() {
  static uint32_t dernierEcran = 0, dernierBouton = 0;
  static bool premier = true;
  BLE.poll();
  if (premier || millis() - dernierEcran >= 2000) {
    premier = false;
    dernierEcran = millis();
    ecran.clear();
    ecran.title("TRÉSOR");
    ecran.face(SteamiFace::LOVE, true);
    ecran.subtitle("À trouver !", NOM_BALISE, "GAUCHE : menu");
    ecran.show();
  }
  if (millis() - dernierBouton >= 50) {
    dernierBouton = millis();
    if (sortieDemandee()) {
      BLE.stopAdvertise();
      premier = true;
      return false;
    }
  }
  return true;
}

// =============================================================================
// Chercheur (scanner)
// =============================================================================

void lancerChercheur() {
  baliseVue = false;
  premiereMesure = true;
  rssiCourant = RSSI_MIN;
  zone = 0;
  etapeBip = BIP_DEBUT;

  ecran.clear();
  ecran.title("CHERCHEUR");
  ecran.face(SteamiFace::SURPRISED, true);
  ecran.subtitle("Démarrage...", "GAUCHE : menu");
  ecran.show();
  delay(800);
  BLE.scan(true);                         // avec les doublons : chaque annonce donne une mesure
}

void ecouterBalise() {
  BLEDevice d = BLE.available();
  while (d) {
    if (d.hasLocalName() && d.localName() == NOM_BALISE) {
      int brut = d.rssi();
      if (premiereMesure) {
        rssiCourant = brut;
        premiereMesure = false;
      } else {
        rssiCourant = EMA_ALPHA * brut + (1 - EMA_ALPHA) * rssiCourant;
      }
      int proximite = rssiVersProximite(rssiCourant);
      int avant = zone;
      changerZone(proximite);
      derniereBalise = millis();
      baliseVue = true;
      if (zone != avant) {
        Serial.print("ema=");
        Serial.print(rssiCourant, 1);
        Serial.print(" dBm  prox=");
        Serial.print(proximite);
        Serial.print("%  -> ");
        Serial.println(ZONES[zone].nom);
      }
    }
    d = BLE.available();
  }
}

void dessinerChercheur() {
  ecran.clear();
  if (baliseVue) {
    int proximite = rssiVersProximite(rssiCourant);
    const Zone& z = ZONES[zone];
    char ligne1[12], ligne2[8];
    snprintf(ligne1, sizeof ligne1, "%d dBm", (int)rssiCourant);
    snprintf(ligne2, sizeof ligne2, "%d%%", proximite);
    ecran.gauge(proximite, 0, 100, z.couleur);
    ecran.title(z.nom);
    ecran.face(z.visage, true);
    ecran.subtitle(ligne1, ligne2);
  } else {
    ecran.title("RECHERCHE...");
    ecran.face(SteamiFace::SURPRISED, true);
    ecran.subtitle("Écoute de", NOM_BALISE);
  }
  ecran.show();
}

// Faux quand le joueur revient au menu.
bool chercheur() {
  static uint32_t dernierSignal = 0, dernierEcran = 0, dernierBouton = 0;
  ecouterBalise();

  if (millis() - dernierSignal >= PERIODE_SIGNAL_MS) {
    dernierSignal = millis();
    if (baliseVue && millis() - derniereBalise > SIGNAL_TIMEOUT_MS) {
      baliseVue = false;
      premiereMesure = true;
      rssiCourant = RSSI_MIN;
      zone = 0;
      Serial.println("Signal perdu");
    }
  }

  buzzer();

  if (millis() - dernierEcran >= PERIODE_ECRAN_MS) {
    dernierEcran = millis();
    dessinerChercheur();
  }

  if (millis() - dernierBouton >= 50) {
    dernierBouton = millis();
    if (sortieDemandee()) {
      noTone(SPEAKER);
      BLE.stopScan();
      return false;
    }
  }
  return true;
}

// =============================================================================
// Programme principal
// =============================================================================

enum Mode { CHOIX, TRESOR, CHERCHEUR };
Mode mode = CHOIX;

void setup() {
  Serial.begin(115200);
  ecran.begin();                          // en premier : l'image de l'écran demande beaucoup de RAM
  boutons.begin();
  pinMode(SPEAKER, OUTPUT);
  if (!BLE.begin()) {
    Serial.println("BLE indisponible : vérifier la pile radio de la carte");
  }
}

void loop() {
  switch (mode) {
    case CHOIX:
      attenteSortie = true;
      gaucheAppuye = false;
      if (choisirMode()) {
        lancerTresor();
        mode = TRESOR;
      } else {
        lancerChercheur();
        mode = CHERCHEUR;
      }
      break;
    case TRESOR:
      if (!tresor()) mode = CHOIX;
      break;
    case CHERCHEUR:
      if (!chercheur()) mode = CHOIX;
      break;
  }
}
