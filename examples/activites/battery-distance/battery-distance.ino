// Activité « Consommation du capteur de distance » : portage du programme MicroPython
// activites/battery-distance de micropython-steami-sample.
//
// Compare le courant moyen de la batterie capteur de distance VL53L1X arrêté (OFF) et
// en mesure (ON), 10 mesures chacune, une par seconde. Affiche les deux moyennes,
// l'écart et la distance lue, puis recommence. Un tour dure environ 26 s.
//
// « OFF » arrête vraiment la mesure continue du capteur (stopRanging()) et « ON » lit
// la distance à chaque mesure du courant. Le programme MicroPython lisait la distance
// une seule fois, avant la série « ON », et laissait le capteur tourner ensuite : ses
// deux séries mesuraient le même état.
//
// Mesures valables sur batterie, USB débranché : avec l'USB, la jauge voit la charge
// (courant positif). Le courant est négatif en décharge, le croquis change son signe
// pour afficher une consommation positive.
//
// Sans jauge de batterie (BQ27441 absente, erreur E10), le croquis le dit sur le port série et
// à l'écran au lieu de mesurer 0 mA, puis attend sans rien faire (RESET le relance).

#include <SteamiBattery.h>
#include <SteamiBoard.h>
#include <SteamiDistance.h>
#include <SteamiScreen.h>
#include <SteamiVL53L1X.h>

const int N_MESURES = 10;

SteamiScreen ecran;
SteamiBattery batterie;
SteamiDistance distance;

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

// --- Mesure ------------------------------------------------------------------

int dist = -1;  // dernière distance lue, en mm (-1 : pas de mesure)

// Moyenne de N_MESURES lectures du courant, une par seconde. Avec lireDistance, la
// distance est lue juste avant chaque lecture du courant.
float mesurerMoyenne(bool lireDistance) {
  long somme = 0;
  for (int i = 0; i < N_MESURES; i++) {
    if (lireDistance) {
      dist = distance.read();  // relance la mesure continue si elle est arrêtée
    }
    somme += -batterie.current();  // négatif en décharge : consommation positive
    delay(1000);
  }
  return (float)somme / N_MESURES;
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
  distance.begin();
}

void loop() {
  // Capteur arrêté
  SteamiVL53L1X* capteur = Steami.vl53l1x();  // nullptr sans capteur
  if (capteur != nullptr) {
    capteur->stopRanging();
  }
  float arret = mesurerMoyenne(false);
  Serial.println("================================");
  Serial.print("Consommation capteur OFF: ");
  Serial.print(arret, 2);
  Serial.println(" mA");

  // Capteur en mesure
  float marche = mesurerMoyenne(true);
  Serial.print("Distance: ");
  Serial.print(dist);
  Serial.print(" mm, consommation capteur ON: ");
  Serial.print(marche, 2);
  Serial.println(" mA");

  ecran.clear();
  String lignes[] = {
      "Consommation",
      "capteur VL53L1X",
      "OFF: " + String(arret, 1) + " mA",
      "ON : " + String(marche, 1) + " mA",
      "Diff: " + String(marche - arret, 1) + " mA",
      "Distance:",
      String(dist) + " mm",
  };
  afficherLignes(lignes, 7);
  ecran.show();

  delay(5000);  // avant la prochaine mesure
  ecran.clear();
  ecran.show();
  delay(1000);
}
