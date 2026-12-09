// Dialogue BLE entre deux cartes, côté central (le client GATT). La carte
// cherche les cartes STeaMi-* et les liste à l'écran : A et B choisissent,
// MENU se connecte. Connectée, elle écrit son nom Client-XXXX (fin de son
// adresse MAC) chez le périphérique, puis lit chaque seconde la distance qu'il
// mesure et l'affiche ; MENU se déconnecte et relance la recherche.
// À utiliser avec l'activité ble-steami-talk-peripheral sur une autre carte.
//
// Portage du programme activites/ble-steami-talk-central de micropython-steami-sample,
// avec les mêmes UUID : un central Arduino parle à un périphérique MicroPython,
// et l'inverse. Comme l'original, la liste est refaite à chaque recherche
// d'une seconde et retient toute carte dont le nom commence par « STeaMi » ;
// une carte qui n'accepte pas de connexion (une balise) échoue au bout de 5 s.
// Correction de l'original : la sélection reste dans la liste quand celle-ci
// raccourcit (l'original pouvait s'arrêter sur un indice hors de la liste).

#include <STM32duinoBLE.h>
#include <SteamiScreen.h>
#include <SteamiButtons.h>

const char UUID_SERVICE[] = "181A";
const char UUID_DISTANCE[] = "2A6E";
const char UUID_NOM[] = "12345678-1234-5678-1234-56789abcdef0";

const uint32_t DUREE_RECHERCHE_MS = 1000;
const uint32_t PAUSE_RECHERCHE_MS = 100;
const int MAX_APPAREILS = 8;

SteamiScreen ecran;
SteamiButtons boutons;

char nom[12];                             // "Client-XXXX"

// Cartes de la dernière recherche, et celles de la recherche en cours.
BLEDevice appareils[MAX_APPAREILS];
char nomsAppareils[MAX_APPAREILS][21];
int nbAppareils = 0;
BLEDevice trouves[MAX_APPAREILS];
char nomsTrouves[MAX_APPAREILS][21];
int nbTrouves = 0;
int choix = 0;

bool recherche = false;                   // une recherche est en cours
uint32_t debutRecherche = 0, finRecherche = 0;

// Connexion
BLEDevice connecte;
char nomConnecte[21];
uint32_t derniereLecture = 0;

// "Client-XXXX" : XXXX = les deux derniers octets de l'adresse MAC.
void nomDepuisMac(const char* prefixe, char* sortie, size_t taille) {
  String mac = BLE.address();             // "xx:xx:xx:xx:xx:xx"
  mac.toUpperCase();
  snprintf(sortie, taille, "%s-%c%c%c%c", prefixe, mac[12], mac[13], mac[15], mac[16]);
}

void copier(char* destination, size_t taille, const char* source) {
  strncpy(destination, source, taille - 1);
  destination[taille - 1] = '\0';
}

// =============================================================================
// Recherche
// =============================================================================

void lancerRecherche() {
  Serial.println("--- Scan en cours ---");
  nbTrouves = 0;
  BLE.scan(true);
  recherche = true;
  debutRecherche = millis();
}

void rechercher() {
  if (!recherche) {
    if (millis() - finRecherche >= PAUSE_RECHERCHE_MS) lancerRecherche();
    return;
  }
  BLEDevice d = BLE.available();
  while (d) {
    String n = d.hasLocalName() ? d.localName() : String("");
    if (n.startsWith("STeaMi")) {
      bool deja = false;
      for (int i = 0; i < nbTrouves; i++) {
        if (trouves[i] == d) deja = true;
      }
      if (!deja && nbTrouves < MAX_APPAREILS) {
        Serial.print("Trouvé : ");
        Serial.println(n);
        trouves[nbTrouves] = d;
        copier(nomsTrouves[nbTrouves], sizeof nomsTrouves[0], n.c_str());
        nbTrouves++;
      }
    }
    d = BLE.available();
  }
  if (millis() - debutRecherche >= DUREE_RECHERCHE_MS) {
    BLE.stopScan();
    recherche = false;
    finRecherche = millis();
    for (int i = 0; i < nbTrouves; i++) {
      appareils[i] = trouves[i];
      copier(nomsAppareils[i], sizeof nomsAppareils[0], nomsTrouves[i]);
    }
    nbAppareils = nbTrouves;
    if (choix >= nbAppareils) choix = 0;
  }
}

// Liste des cartes sans le préfixe commun : sur 240 px, "> STeaMi-XXXX" serait coupé.
void dessinerListe() {
  ecran.clear();
  ecran.text(nom, SteamiAt::N);
  if (nbAppareils == 0) {
    ecran.text("Aucun appareil", SteamiAt::CENTER);
  } else {
    const char* noms[MAX_APPAREILS];
    for (int i = 0; i < nbAppareils; i++) {
      const char* n = nomsAppareils[i];
      noms[i] = strncmp(n, "STeaMi-", 7) == 0 ? n + 7 : n;
    }
    ecran.menu(noms, nbAppareils, choix);
  }
  ecran.show();
}

// =============================================================================
// Connexion
// =============================================================================

// Se connecte, écrit le nom de la carte ; faux en cas d'échec.
bool connecter(BLEDevice& appareil, const char* nomAppareil) {
  Serial.print("Connexion à ");
  Serial.print(nomAppareil);
  Serial.print(" @ ");
  Serial.println(appareil.address());
  if (!appareil.connect()) {              // 5 s au plus
    Serial.println("Délai de connexion écoulé");
    return false;
  }
  if (!appareil.discoverService(UUID_SERVICE)) {
    Serial.println("Échec de la découverte du service : service introuvable");
    appareil.disconnect();
    return false;
  }
  BLECharacteristic distance = appareil.characteristic(UUID_DISTANCE);
  BLECharacteristic caracNom = appareil.characteristic(UUID_NOM);
  if (!distance || !caracNom) {
    Serial.println("Échec de la découverte du service : caractéristique introuvable");
    appareil.disconnect();
    return false;
  }
  if (!caracNom.writeValue(nom)) {        // écrit notre nom dans la caractéristique
    Serial.println("Échec de la découverte du service : écriture refusée");
    appareil.disconnect();
    return false;
  }
  Serial.print("Nom envoyé : ");
  Serial.println(nom);
  connecte = appareil;
  copier(nomConnecte, sizeof nomConnecte, nomAppareil);
  derniereLecture = millis() - 1000;      // première lecture tout de suite
  return true;
}

// Lit la distance chaque seconde ; faux quand la connexion est finie.
bool suivre() {
  if (!connecte.connected()) return false;
  if (millis() - derniereLecture < 1000) return true;
  derniereLecture = millis();
  // Cherchée à chaque lecture : une BLECharacteristic ne se recopie pas sans risque (operator=).
  BLECharacteristic caracDistance = connecte.characteristic(UUID_DISTANCE);
  if (!caracDistance || !caracDistance.read() || caracDistance.valueLength() < 2) {
    Serial.println("Erreur de lecture");
    return false;
  }
  const uint8_t* v = caracDistance.value();
  int16_t distanceMm = (int16_t)(v[0] | (v[1] << 8));
  Serial.print("Distance: ");
  Serial.println(distanceMm);

  char ligne[12];
  snprintf(ligne, sizeof ligne, "%d mm", distanceMm);
  ecran.clear();
  ecran.text(nomConnecte, SteamiAt::N);
  ecran.text(ligne, SteamiAt::CENTER);
  ecran.show();
  return true;
}

void finConnexion() {
  if (connecte.connected()) connecte.disconnect();
  connecte = BLEDevice();
  Serial.println("Déconnecté");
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
  nomDepuisMac("Client", nom, sizeof nom);
  Serial.print("Nom du central : ");
  Serial.println(nom);
}

void loop() {
  static uint32_t dernierEcran = 0;

  if (connecte) {
    if (boutons.wasPressed(SteamiButton::MENU)) {
      Serial.println("Déconnexion...");
      finConnexion();
    } else if (!suivre()) {
      finConnexion();
    }
    return;
  }

  rechercher();

  if (nbAppareils > 0) {
    if (boutons.wasPressed(SteamiButton::A)) choix = (choix + 1) % nbAppareils;
    if (boutons.wasPressed(SteamiButton::B)) choix = (choix + nbAppareils - 1) % nbAppareils;
  } else {
    boutons.wasPressed(SteamiButton::A);  // un appui sans carte est oublié
    boutons.wasPressed(SteamiButton::B);
  }

  if (boutons.wasPressed(SteamiButton::MENU)) {
    if (nbAppareils == 0) {
      Serial.println("Aucun appareil trouvé.");
    } else {
      if (recherche) {
        BLE.stopScan();
        recherche = false;
      }
      BLEDevice appareil = appareils[choix];
      char nomAppareil[21];
      copier(nomAppareil, sizeof nomAppareil, nomsAppareils[choix]);
      if (!connecter(appareil, nomAppareil)) finRecherche = millis();
      return;
    }
  }

  if (millis() - dernierEcran >= 100) {
    dernierEcran = millis();
    dessinerListe();
  }
}
