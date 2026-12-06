// Activité « Consommation des annonces BLE » : portage du programme MicroPython
// activites/battery-ble-mode de micropython-steami-sample.
//
// Mesure en boucle le courant moyen de la batterie (10 mesures, une toutes les 0,5 s,
// après 1 s de stabilisation) :
//   T     : témoin, radio au repos ;
//   ADV R : annonce BLE rapide (toutes les 100 ms, nom STM32WB55_FAST) ;
//   ADV L : annonce BLE lente (toutes les 1 s, nom STM32WB55_SLOW), suivie de 1 s de
//           sommeil léger.
// Chaque annonce, non connectable, dure 5 s et porte une valeur aléatoire (0 à 255) en
// donnée constructeur : 2 octets petit-boutistes sans identifiant de fabricant, comme
// struct.pack("h", ...) en MicroPython. Les 3 moyennes s'affichent à l'écran.
//
// Le programme MicroPython lançait ses annonces dans des tâches asyncio qui ne
// tournaient jamais (pas de boucle asyncio) : ses séries ADV ne mesuraient que la radio
// allumée. Ici, l'annonce est émise pendant la série.
//
// Sommeil léger : machine.lightsleep() n'a pas d'équivalent sans la bibliothèque
// STM32LowPower. Le croquis met le cœur du processeur en mode Sleep du STM32 (fonction
// HAL du cœur Arduino) jusqu'à la prochaine interruption ; celle du SysTick le réveille
// chaque milliseconde. C'est moins profond que le mode Stop de machine.lightsleep().
// Comme en MicroPython, les mesures attendent la fin du sommeil.
//
// Mesures valables sur batterie, USB débranché : avec l'USB, la jauge voit la charge
// (courant positif). Le courant est négatif en décharge.
//
// Sans jauge de batterie (BQ27441 absente, erreur E10), le croquis le dit sur le port série et
// à l'écran au lieu de mesurer 0 mA, puis attend sans rien faire (RESET le relance).

#include <STM32duinoBLE.h>
#include <SteamiBattery.h>
#include <SteamiScreen.h>

const int N_MESURES = 10;
const unsigned long DUREE_ANNONCE_MS = 5000;  // timeout_ms de l'annonce MicroPython

SteamiScreen ecran;
SteamiBattery batterie;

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

// --- Annonce BLE -------------------------------------------------------------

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

// Annonce non connectable, intervalle en unités de 0,625 ms.
void annoncer(const char* nom, uint16_t intervalle) {
  preparerAnnonce(nom, random(256));
  BLE.setAdvertisingInterval(intervalle);
  BLE.setConnectable(false);
  BLE.advertise();
}

// Sommeil léger du cœur du processeur pendant ms millisecondes.
void sommeilLeger(unsigned long ms) {
  unsigned long debut = millis();
  while (millis() - debut < ms) {
    HAL_PWR_EnterSLEEPMode(PWR_MAINREGULATOR_ON, PWR_SLEEPENTRY_WFI);
  }
}

// --- Mesure ------------------------------------------------------------------

bool annonceEnCours = false;
bool sommeilApres = false;
unsigned long debutAnnonce = 0;

// Attend ms millisecondes ; arrête l'annonce au bout de DUREE_ANNONCE_MS, puis dort
// 1 s si sommeilApres.
void attendre(unsigned long ms) {
  unsigned long debut = millis();
  while (millis() - debut < ms) {
    BLE.poll();
    if (annonceEnCours && millis() - debutAnnonce >= DUREE_ANNONCE_MS) {
      BLE.stopAdvertise();
      annonceEnCours = false;
      if (sommeilApres) {
        sommeilLeger(1000);  // mettre en sommeil pendant l'attente
      }
    }
  }
}

// Moyenne de N_MESURES lectures du courant, une toutes les 0,5 s, après 1 s de
// stabilisation.
float mesurerMoyenne() {
  attendre(1000);  // stabilisation
  long somme = 0;
  for (int i = 0; i < N_MESURES; i++) {
    somme += batterie.current();
    attendre(500);
  }
  if (annonceEnCours) {
    BLE.stopAdvertise();
    annonceEnCours = false;
  }
  return (float)somme / N_MESURES;
}

// Mesure pendant une annonce.
float mesurerAnnonce(const char* nom, uint16_t intervalle, bool sommeil) {
  annoncer(nom, intervalle);
  debutAnnonce = millis();
  annonceEnCours = true;
  sommeilApres = sommeil;
  return mesurerMoyenne();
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
}

void loop() {
  // Test 1 : témoin
  Serial.println(">> TEMOIN (repos)");
  float temoin = mesurerMoyenne();
  Serial.print("[TEMOIN] Consommation : ");
  Serial.print(temoin, 2);
  Serial.println(" mA");

  // Test 2 : annonce rapide
  Serial.println(">> Advertising rapide (100ms interval)");
  float rapide = mesurerAnnonce("STM32WB55_FAST", 160, false);  // 160 x 0,625 ms = 100 ms
  afficherEcart("[ADV RAPIDE] Consommation : ", rapide, temoin);

  // Test 3 : annonce lente et sommeil léger
  Serial.println(">> Advertising lent (1s interval) + lightsleep");
  float lente = mesurerAnnonce("STM32WB55_SLOW", 1600, true);  // 1600 x 0,625 ms = 1 s
  afficherEcart("[ADV LENT + SLEEP] Consommation : ", lente, temoin);

  ecran.clear();
  String lignes[] = {
      "T: " + String(temoin, 1) + " mA",
      "ADV R: " + String(rapide, 1) + " mA",
      "ADV L: " + String(lente, 1) + " mA",
  };
  afficherLignes(lignes, 3);
  ecran.show();

  delay(5000);  // avant une nouvelle série de mesures
  ecran.clear();
  ecran.show();
}
