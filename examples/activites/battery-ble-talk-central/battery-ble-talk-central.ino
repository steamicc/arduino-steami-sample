// Activité « Consommation d'une connexion BLE, côté central » : portage du programme
// MicroPython activites/battery-ble-talk-central de micropython-steami-sample.
// L'autre carte fait tourner battery-ble-talk-peripheral (ou le programme MicroPython
// peripheral).
//
// La carte, nommée Client- suivi des 2 derniers octets de son adresse, cherche en
// boucle (scans de 1 s) les cartes STeaMi-xxxx et les liste dans un menu : A descend,
// B remonte, MENU se connecte à la carte choisie. Connectée, elle écrit son nom dans la
// caractéristique 12345678-1234-5678-1234-56789abcdef0 du service 0x181A, puis lit
// chaque seconde la distance (caractéristique 0x2A6E, int16 petit-boutiste, en mm) et
// l'affiche. MENU se déconnecte et relance la recherche.
//
// Le port série donne le courant moyen de la batterie (une mesure toutes les 0,25 s)
// pendant chaque scan (1 s), pendant la connexion (5 s) et, connectée, pendant chaque
// seconde de lecture. connect() et la découverte des services bloquent le croquis :
// la série « Connexion » ne lit le courant qu'avant et après eux.
//
// Bogues du programme MicroPython corrigés : le choix du menu n'était pas recadré
// quand la liste rétrécissait (MENU arrêtait alors le programme), et une nouvelle
// série « Connecté » partait chaque seconde avant la fin de la précédente.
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
#include <SteamiScreen.h>

const char UUID_SERVICE[] = "181a";
const char UUID_DISTANCE[] = "2a6e";
const char UUID_NOM[] = "12345678-1234-5678-1234-56789abcdef0";
const unsigned long DUREE_SCAN_MS = 1000;
const int MAX_APPAREILS = 8;

SteamiScreen ecran;
SteamiBattery batterie;
SteamiButtons boutons;

char nomCarte[12];  // "Client-XXXX"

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

Mesure mesureCourante;   // « Scan » ou « Connecté »
Mesure mesureConnexion;  // « Connexion »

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

// --- Recherche des cartes ----------------------------------------------------

// Résultat du dernier scan complet (le menu) et du scan en cours.
BLEDevice appareils[MAX_APPAREILS];
char nomsAppareils[MAX_APPAREILS][21];
const char* menuNoms[MAX_APPAREILS];
int nAppareils = 0;
int choix = 0;

BLEDevice trouves[MAX_APPAREILS];
char nomsTrouves[MAX_APPAREILS][21];
int nTrouves = 0;

bool scanEnCours = false;
unsigned long debutScan = 0;
unsigned long finScan = 0;

void lancerScan() {
  Serial.println("--- Scan en cours ---");
  if (!mesureCourante.active) {
    demarrerMesure(mesureCourante, "Scan", DUREE_SCAN_MS);
  }
  nTrouves = 0;
  BLE.scan();  // sans les doublons : chaque carte une fois par scan
  scanEnCours = true;
  debutScan = millis();
}

// Garde les cartes dont le nom commence par STeaMi, une fois chacune.
void ecouter() {
  BLEDevice appareil = BLE.available();
  while (appareil) {
    String nom = appareil.localName();
    bool connu = false;
    for (int i = 0; i < nTrouves; i++) {
      connu = connu || trouves[i].address() == appareil.address();
    }
    if (nom.startsWith("STeaMi") && !connu && nTrouves < MAX_APPAREILS) {
      Serial.print("Trouvé : ");
      Serial.println(nom);
      trouves[nTrouves] = appareil;
      strncpy(nomsTrouves[nTrouves], nom.c_str(), 20);
      nomsTrouves[nTrouves][20] = '\0';
      nTrouves++;
    }
    appareil = BLE.available();
  }
}

// Fin du scan : sa liste remplace celle du menu.
void finirScan() {
  BLE.stopScan();
  scanEnCours = false;
  finScan = millis();
  nAppareils = nTrouves;
  for (int i = 0; i < nAppareils; i++) {
    appareils[i] = trouves[i];
    strcpy(nomsAppareils[i], nomsTrouves[i]);
    menuNoms[i] = nomsAppareils[i];
  }
  choix = nAppareils > 0 ? constrain(choix, 0, nAppareils - 1) : 0;
}

// --- Connexion ---------------------------------------------------------------

bool connecte = false;
BLEDevice peripherique;
BLECharacteristic distanceCar;
char nomPeripherique[21];
unsigned long prochaineLecture = 0;

void revenirAuScan() {
  connecte = false;
  finScan = millis() - 100;  // nouveau scan tout de suite
}

void connecter() {
  if (scanEnCours) {
    BLE.stopScan();
    scanEnCours = false;
  }
  peripherique = appareils[choix];
  strcpy(nomPeripherique, nomsAppareils[choix]);
  Serial.print("Connexion à ");
  Serial.print(nomPeripherique);
  Serial.print(" @ ");
  Serial.println(peripherique.address());

  demarrerMesure(mesureConnexion, "Connexion", 5000);
  suivreMesure(mesureConnexion);  // une lecture avant connect(), qui bloque
  if (!peripherique.connect()) {  // 5 s au plus
    Serial.println("Délai de connexion écoulé");
    revenirAuScan();
    return;
  }
  BLECharacteristic nomCar;
  distanceCar = BLECharacteristic();  // oublie celle de la connexion précédente
  if (peripherique.discoverAttributes()) {
    BLEService service = peripherique.service(UUID_SERVICE);
    distanceCar = service.characteristic(UUID_DISTANCE);
    nomCar = service.characteristic(UUID_NOM);
  }
  if (!distanceCar || !nomCar || !nomCar.writeValue(nomCarte)) {
    Serial.println("Échec de la découverte du service");
    peripherique.disconnect();
    revenirAuScan();
    return;
  }
  Serial.print("Nom envoyé : ");
  Serial.println(nomCarte);
  connecte = true;
  prochaineLecture = millis();
}

void deconnecte() {
  Serial.println("Déconnecté");
  revenirAuScan();
}

// Lit la distance du périphérique et l'affiche.
void lireDistance() {
  if (!mesureCourante.active) {
    demarrerMesure(mesureCourante, "Connecté", 1000);
  }
  if (!distanceCar.read() || distanceCar.valueLength() < 2) {
    Serial.println("Erreur de lecture");
    peripherique.disconnect();
    deconnecte();
    return;
  }
  const uint8_t* v = distanceCar.value();
  int16_t mm = (int16_t)(v[0] | (v[1] << 8));
  Serial.print("Distance: ");
  Serial.println(mm);

  ecran.clear();
  ecran.title(nomPeripherique);
  ecran.text((String(mm) + " mm").c_str(), SteamiAt::CENTER);
  ecran.show();
}

// --- Programme ---------------------------------------------------------------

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
  boutons.begin();
  if (!BLE.begin()) {
    Serial.println("BLE indisponible : vérifier la pile radio de la carte");
  }
  String adresse = BLE.address();  // "aa:bb:cc:dd:ee:ff"
  String suffixe = adresse.substring(12, 14) + adresse.substring(15, 17);
  suffixe.toUpperCase();
  snprintf(nomCarte, sizeof nomCarte, "Client-%s", suffixe.c_str());
  Serial.print("Nom du central : ");
  Serial.println(nomCarte);
}

void loop() {
  static unsigned long dernierAffichage = 0;
  BLE.poll();
  suivreMesure(mesureCourante);
  suivreMesure(mesureConnexion);

  bool a = boutons.wasPressed(SteamiButton::A);
  bool b = boutons.wasPressed(SteamiButton::B);
  bool menu = boutons.wasPressed(SteamiButton::MENU);

  if (connecte) {
    if (menu) {
      Serial.println("Déconnexion...");
      peripherique.disconnect();
      deconnecte();
    } else if (!peripherique.connected()) {
      deconnecte();
    } else if ((long)(millis() - prochaineLecture) >= 0) {
      prochaineLecture = millis() + 1000;
      lireDistance();
    }
    return;
  }

  // Recherche : un scan de 1 s, une pause de 0,1 s, et ainsi de suite
  if (scanEnCours) {
    ecouter();
    if (millis() - debutScan >= DUREE_SCAN_MS) {
      finirScan();
    }
  } else if (millis() - finScan >= 100) {
    lancerScan();
  }

  if (a && nAppareils > 0) {
    choix = (choix + 1) % nAppareils;
  }
  if (b && nAppareils > 0) {
    choix = (choix - 1 + nAppareils) % nAppareils;
  }
  if (menu) {
    if (nAppareils == 0) {
      Serial.println("Aucun appareil trouvé.");
    } else {
      connecter();
      return;
    }
  }

  // Écran, toutes les 0,1 s
  if (millis() - dernierAffichage >= 100) {
    dernierAffichage = millis();
    ecran.clear();
    ecran.title(nomCarte);
    if (nAppareils == 0) {
      ecran.text("Aucun appareil", SteamiAt::CENTER);
    } else {
      choix = ecran.menu(menuNoms, nAppareils, choix);
    }
    ecran.show();
  }
}
