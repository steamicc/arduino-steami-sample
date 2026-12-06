// Activité « Consommation du capteur de température et d'humidité » : portage du
// programme MicroPython activites/battery-temp-humidity de
// micropython-steami-sample.
//
// Mesure le courant moyen de la batterie (5 mesures, une toutes les 0,5 s) capteur au
// repos (OFF), puis en lisant la température (TEMP), l'humidité (HUM) et les deux
// (BOTH), après 2 s de stabilisation. Affiche les moyennes et les dernières valeurs,
// puis recommence. Un tour dure environ 25 s.
//
// Pendant les séries TEMP, HUM et BOTH, le capteur est lu en boucle, sans pause, de la
// stabilisation à la dernière mesure. Le programme MicroPython le lisait une seule fois,
// avant la stabilisation : ses quatre séries mesuraient le même repos. Température et
// humidité viennent de la même puce (WSEN-HIDS sur V1a et V1b, BME280 sur V1c).
//
// Mesures valables sur batterie, USB débranché : avec l'USB, la jauge voit la charge
// (courant positif). Le courant est négatif en décharge, le croquis change son signe
// pour afficher une consommation positive.
//
// Sans jauge de batterie (BQ27441 absente, erreur E10), le croquis le dit sur le port série et
// à l'écran au lieu de mesurer 0 mA, puis attend sans rien faire (RESET le relance).

#include <SteamiBattery.h>
#include <SteamiHumidity.h>
#include <SteamiScreen.h>
#include <SteamiTemperature.h>

const int N_MESURES = 5;

SteamiScreen ecran;
SteamiBattery batterie;
SteamiTemperature temperature;
SteamiHumidity humidite;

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

float temp = NAN;  // dernières valeurs lues
float hum = NAN;

// Attend ms millisecondes en lisant en boucle la température et/ou l'humidité.
void attendre(unsigned long ms, bool lireTemp, bool lireHum) {
  unsigned long debut = millis();
  do {
    if (lireTemp) {
      temp = temperature.read();
    }
    if (lireHum) {
      hum = humidite.read();
    }
  } while (millis() - debut < ms);
}

// Moyenne de N_MESURES lectures du courant, une toutes les 0,5 s. Quand le capteur est
// lu, la série commence par 2 s de stabilisation.
float mesurerMoyenne(bool lireTemp, bool lireHum) {
  if (lireTemp || lireHum) {
    attendre(2000, lireTemp, lireHum);  // stabilisation
  }
  long somme = 0;
  for (int i = 0; i < N_MESURES; i++) {
    somme += -batterie.current();  // négatif en décharge : consommation positive
    attendre(500, lireTemp, lireHum);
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
  temperature.begin();
  humidite.begin();
}

void loop() {
  Serial.println("================================");

  // 1. Capteur au repos
  float repos = mesurerMoyenne(false, false);
  Serial.print("Consommation capteur OFF: ");
  Serial.print(repos, 2);
  Serial.println(" mA");
  delay(1000);

  // 2. Température seule
  float consoTemp = mesurerMoyenne(true, false);
  Serial.print("Temp: ");
  Serial.print(temp, 1);
  Serial.print("C, consommation TEMP: ");
  Serial.print(consoTemp, 2);
  Serial.println(" mA");
  delay(1000);

  // 3. Humidité seule
  float consoHum = mesurerMoyenne(false, true);
  Serial.print("Hum: ");
  Serial.print(hum, 1);
  Serial.print("%, consommation HUM: ");
  Serial.print(consoHum, 2);
  Serial.println(" mA");
  delay(1000);

  // 4. Température et humidité
  float consoBoth = mesurerMoyenne(true, true);
  Serial.print("Temp: ");
  Serial.print(temp, 1);
  Serial.print("C, Hum: ");
  Serial.print(hum, 1);
  Serial.print("%, consommation BOTH: ");
  Serial.print(consoBoth, 2);
  Serial.println(" mA");

  ecran.clear();
  String lignes[] = {
      "Consommation",
      "OFF : " + String(repos, 1) + " mA",
      "TEMP: " + String(consoTemp, 1) + " mA",
      "HUM : " + String(consoHum, 1) + " mA",
      "BOTH: " + String(consoBoth, 1) + " mA",
      "T:" + String(temp, 1) + "C",
      "H:" + String(hum, 1) + "%",
  };
  afficherLignes(lignes, 7);
  ecran.show();

  delay(5000);  // avant une nouvelle série
  ecran.clear();
  ecran.show();
  delay(1000);
}
