// Activité « Consommation de l'écran » : portage du programme MicroPython
// activites/battery-screen de micropython-steami-sample.
//
// Mesure le courant moyen de la batterie avec l'écran vide (noir), avec un texte
// centré, puis tout blanc (10 mesures chacune, une par seconde, après 2 s de
// stabilisation). Affiche les trois moyennes, puis recommence 15 s plus tard.
//
// L'écran reste allumé dans les trois cas. Sur l'écran OLED (V1a, V1b), un pixel noir
// est éteint : l'écart entre vide et blanc est net. Sur l'écran rond rétroéclairé
// (V1c), la couleur change peu la consommation.
//
// Mesures valables sur batterie, USB débranché : avec l'USB, la jauge voit la charge
// (courant positif). Le courant est négatif en décharge, le croquis change son signe
// pour afficher une consommation positive.
//
// Sans jauge de batterie (BQ27441 absente, erreur E10), le croquis le dit sur le port série et
// à l'écran au lieu de mesurer 0 mA, puis attend sans rien faire (RESET le relance).

#include <SteamiBattery.h>
#include <SteamiScreen.h>

const int N_MESURES = 10;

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

// --- Mesure ------------------------------------------------------------------

// Moyenne de N_MESURES lectures du courant, une par seconde, 2 s après avoir dessiné
// l'écran à mesurer.
float mesurerMoyenne() {
  delay(2000);  // stabilisation
  long somme = 0;
  for (int i = 0; i < N_MESURES; i++) {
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
}

void loop() {
  ecran.clear();
  ecran.show();
  Serial.println("=== Mesure de consommation d'energie ===");

  // 1. Écran vide : allumé, aucun pixel dessiné
  ecran.clear();
  ecran.show();
  float vide = mesurerMoyenne();
  Serial.print("1. Moyenne consommation ecran vide : ");
  Serial.print(vide, 2);
  Serial.println(" mA");

  // 2. Écran avec un texte
  ecran.clear();
  ecran.text("Consommation:", SteamiAt::CENTER);
  ecran.show();
  float texte = mesurerMoyenne();
  Serial.print("2. Moyenne consommation ecran avec texte : ");
  Serial.print(texte, 2);
  Serial.println(" mA");

  // 3. Écran plein : tous les pixels en blanc
  ecran.clear(STEAMI_WHITE);
  ecran.show();
  float plein = mesurerMoyenne();
  Serial.print("3. Moyenne consommation plein ecran : ");
  Serial.print(plein, 2);
  Serial.println(" mA");

  ecran.clear();
  String lignes[] = {
      "Moyennes:",
      "pour " + String(N_MESURES) + " mesures",
      "Off : " + String(vide, 1) + " mA",
      "Texte : " + String(texte, 1) + " mA",
      "Full : " + String(plein, 1) + " mA",
  };
  afficherLignes(lignes, 5, 6);
  ecran.show();

  Serial.println("========================================");
  delay(15000);  // avant une nouvelle série de mesures
}
