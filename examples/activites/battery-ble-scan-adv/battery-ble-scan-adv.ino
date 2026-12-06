// Activité « Consommation du scan et des annonces BLE » : portage du programme
// MicroPython activites/battery-ble-scan-adv de micropython-steami-sample.
//
// Mesure en boucle le courant moyen de la batterie (10 mesures, une toutes les 0,5 s) :
//   T : témoin, radio au repos ;
//   S : pendant un scan actif de 20 s, qui affiche sur le port série la valeur reçue
//       des autres cartes STeaMi-xxxx ;
//   A : pendant une annonce non connectable (toutes les 150 ms) qui envoie une valeur
//       aléatoire de 0 à 100.
// S et A commencent par 2 s de stabilisation. L'écran affiche le nom de la carte,
// STeaMi- suivi des 2 derniers octets de son adresse, et les 3 moyennes.
//
// Format de l'annonce, le même qu'en MicroPython pour que les cartes des deux langages
// se comprennent : le nom complet (0x09), puis la donnée constructeur (0xFF) de
// 2 octets, un int16 petit-boutiste sans identifiant de fabricant.
//
// Le programme MicroPython faisait ses mesures avant de lancer le scan et l'annonce :
// ses colonnes S et A mesuraient le repos. Ici, elles sont prises pendant le scan et
// pendant l'annonce, qui dure donc jusqu'à la fin de sa série (7 s au lieu de 5 s).
// STM32duinoBLE ne permet pas de régler l'intervalle et la fenêtre du scan (30 ms en
// MicroPython) : le scan garde ceux de la bibliothèque.
//
// Mesures valables sur batterie, USB débranché : avec l'USB, la jauge voit la charge
// (courant positif). Le courant est négatif en décharge, le croquis change son signe
// pour afficher une consommation positive.
//
// Sans jauge de batterie (BQ27441 absente, erreur E10), le croquis le dit sur le port série et
// à l'écran au lieu de mesurer 0 mA, puis attend sans rien faire (RESET le relance).

#include <STM32duinoBLE.h>
#include <SteamiBattery.h>
#include <SteamiScreen.h>

const unsigned long DUREE_SCAN_MS = 20000;
const unsigned long DUREE_ANNONCE_MS = 5000;  // durée minimale de l'annonce
const int N_MESURES = 10;

SteamiScreen ecran;
SteamiBattery batterie;

char nomCarte[12];  // "STeaMi-XXXX"

// --- Affichage de lignes centrées (show_lines du programme MicroPython) ----

// Vrai si le texte, centré, haut de h pixels à partir de la ligne y, tient dans le
// cercle de l'écran.
bool dansLeCercle(const String& texte, int y, int h) {
  long cy = ecran.centerY();
  long dy = max(labs(y - cy), labs(y + h - 1 - cy));
  long w = ecran.textWidth(texte.c_str());
  long r = ecran.radius();
  return w * w + 4 * dy * dy <= 4 * r * r;
}

// Dessine n lignes centrées, empilées au milieu de l'écran. ecart : espace entre deux
// lignes, en huitièmes de la hauteur du texte ; sur l'écran rond, il diminue jusqu'à 0
// pour que toutes les lignes tiennent dans le cercle.
void afficherLignes(const String lignes[], int n, int ecart = 2) {
  int h = ecran.textHeight();
  int pas = h;
  int haut = 0;
  for (int g = ecart; g >= 0; g--) {
    pas = h + h * g / 8;
    haut = (ecran.height() - (n - 1) * pas - h) / 2;
    bool tout = true;
    for (int i = 0; i < n && tout; i++) {
      tout = dansLeCercle(lignes[i], haut + i * pas, h);
    }
    if (tout) {
      break;
    }
  }
  for (int i = 0; i < n; i++) {
    const char* t = lignes[i].c_str();
    ecran.text(t, (ecran.width() - ecran.textWidth(t)) / 2, haut + i * pas);
  }
}

// --- BLE ---------------------------------------------------------------------

uint8_t trame[31];  // la trame doit rester en mémoire pendant l'annonce
BLEAdvertisingData donneesAnnonce;

// Prépare une trame d'annonce : le nom complet (0x09), puis la donnée constructeur
// (0xFF), valeur en int16 petit-boutiste.
void preparerAnnonce(const char* nom, int16_t valeur) {
  int n = strlen(nom);
  int i = 0;
  trame[i++] = n + 1;
  trame[i++] = 0x09;
  memcpy(trame + i, nom, n);
  i += n;
  trame[i++] = 3;
  trame[i++] = 0xFF;
  trame[i++] = valeur & 0xFF;
  trame[i++] = (valeur >> 8) & 0xFF;
  donneesAnnonce.setRawData(trame, i);
  BLE.setAdvertisingData(donneesAnnonce);
}

bool scanEnCours = false;
unsigned long debutScan = 0;

// Lit les annonces reçues : celles des autres cartes STeaMi-xxxx qui portent une
// donnée constructeur de 2 octets.
void ecouter() {
  BLEDevice appareil = BLE.available();
  while (appareil) {
    String nom = appareil.localName();
    if (nom.startsWith("STeaMi") && nom != nomCarte && appareil.manufacturerDataLength() == 2) {
      uint8_t d[2];
      appareil.manufacturerData(d, 2);
      int16_t valeur = (int16_t)(d[0] | (d[1] << 8));
      Serial.print("Received from ");
      Serial.print(nom);
      Serial.print(": ");
      Serial.println(valeur);
    }
    appareil = BLE.available();
  }
}

// Attend ms millisecondes en lisant les annonces reçues ; arrête le scan au bout de
// DUREE_SCAN_MS.
void attendre(unsigned long ms) {
  unsigned long debut = millis();
  while (millis() - debut < ms) {
    BLE.poll();
    if (scanEnCours) {
      ecouter();
      if (millis() - debutScan >= DUREE_SCAN_MS) {
        BLE.stopScan();
        scanEnCours = false;
        Serial.println(">> SCAN stop");
      }
    }
  }
}

// --- Mesure ------------------------------------------------------------------

// Moyenne de N_MESURES lectures du courant, une toutes les 0,5 s, après 2 s de
// stabilisation si stabiliser.
float mesurerMoyenne(bool stabiliser) {
  if (stabiliser) {
    attendre(2000);
  }
  long somme = 0;
  for (int i = 0; i < N_MESURES; i++) {
    somme += -batterie.current();  // négatif en décharge : consommation positive
    attendre(500);
  }
  return (float)somme / N_MESURES;
}

void afficherEcart(const char* nom, float courant, float temoin) {
  Serial.print(nom);
  Serial.print(courant, 2);
  Serial.print(" mA soit ");
  Serial.print(courant - temoin, 2);
  Serial.println(" mA d'ecart du temoin");
}

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image prend beaucoup de mémoire
  if (!batterie.begin()) {
    Serial.print("No battery gauge: ");
    Serial.println(batterie.error());
    ecran.clear();
    ecran.title("BATTERY");
    ecran.subtitle("No battery gauge", batterie.error());
    ecran.show();
    while (true) {
      delay(1000);
    }
  }
  if (!BLE.begin()) {
    Serial.println("BLE indisponible : vérifier la pile radio de la carte");
  }
  String adresse = BLE.address();  // "aa:bb:cc:dd:ee:ff"
  String suffixe = adresse.substring(12, 14) + adresse.substring(15, 17);
  suffixe.toUpperCase();
  snprintf(nomCarte, sizeof nomCarte, "STeaMi-%s", suffixe.c_str());
  Serial.print("Device name: ");
  Serial.println(nomCarte);
}

void loop() {
  Serial.println("BLE Task: Starting scan...");

  // Témoin
  ecran.clear();
  String attente[] = {"Mesure en", "cours ..."};
  afficherLignes(attente, 2);
  ecran.show();
  float temoin = mesurerMoyenne(false);
  Serial.print("[Conso TEMOIN] ");
  Serial.print(temoin, 2);
  Serial.println(" mA");

  // Réception : scan actif, avec les doublons pour recevoir chaque nouvelle valeur
  Serial.println(">> SCAN start");
  BLE.scan(true);
  debutScan = millis();
  scanEnCours = true;
  float scan = mesurerMoyenne(true);
  while (scanEnCours) {
    attendre(10);  // le scan continue jusqu'à DUREE_SCAN_MS
  }
  afficherEcart("[Conso SCAN] ", scan, temoin);
  attendre(1000);

  // Émission : annonce non connectable, toutes les 150 ms
  Serial.println(">> ADV start");
  int16_t valeur = random(101);  // 0 à 100
  preparerAnnonce(nomCarte, valeur);
  BLE.setAdvertisingInterval(240);  // 240 x 0,625 ms = 150 ms
  BLE.setConnectable(false);
  BLE.advertise();
  unsigned long debutAnnonce = millis();
  float annonce = mesurerMoyenne(true);
  while (millis() - debutAnnonce < DUREE_ANNONCE_MS) {
    attendre(10);
  }
  BLE.stopAdvertise();
  Serial.println(">> ADV stop");
  Serial.print("Advertisement done. Sent random value: ");
  Serial.println(valeur);
  afficherEcart("[Conso ADV] ", annonce, temoin);
  attendre(2000);

  ecran.clear();
  String lignes[] = {
      nomCarte,
      "T : " + String(temoin, 2) + " mA",
      "S : " + String(scan, 2) + " mA",
      "A : " + String(annonce, 2) + " mA",
  };
  afficherLignes(lignes, 4);
  ecran.show();

  attendre(5000);  // avant la prochaine série
  ecran.clear();
  ecran.show();
}
