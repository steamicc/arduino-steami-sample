// Petit projet : une bougie à souffler.
//
// Une flamme danse sur l'écran. Souffler sur la carte l'éteint : un filet de
// fumée monte. A la rallume.
//
// Le microphone entend le souffle comme un bruit fort qui dure. Un claquement
// est fort aussi, mais bref : la flamme ne s'éteint que si le bruit dépasse
// SEUIL_DB pendant DUREE images de suite.
//
// Pour aller plus loin : dessiner trois bougies, à éteindre d'un seul souffle,
// ou régler le seuil sur le bruit de la pièce.
//
// Matériel : le microphone, l'écran et le bouton A de la carte, sur toutes les
// révisions.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiMicrophone.h>

SteamiScreen ecran;
SteamiButtons boutons;
SteamiMicrophone micro;

const float SEUIL_DB = 75;
const int DUREE = 4;  // images de suite au-dessus du seuil

int u;         // unité du dessin : 10 pixels sur l'écran de 240
int cx;        // milieu de la bougie
int hautCire;  // où la cire commence

bool allumee = true;
int imagesFortes = 0;
int etape = 0;  // où en est la fumée

// La moitié, arrondie vers le bas même pour un nombre négatif : -5 donne -3.
int moitie(int n) {
  return n < 0 ? (n - 1) / 2 : n / 2;
}

void dessinerCire() {
  ecran.clear();
  ecran.rect(cx - 2 * u, hautCire, 4 * u, 8 * u, STEAMI_LIGHT, true);
  ecran.line(cx, hautCire - u, cx, hautCire, STEAMI_GRAY);
}

// Une goutte : un disque, et un triangle qui monte jusqu'à la pointe.
void dessinerGoutte(int y, int rayon, int xPointe, int yPointe,
                    SteamiRgb couleur) {
  ecran.circle(cx, y, rayon, couleur, true);
  ecran.triangle(cx - rayon, y, cx + rayon, y, xPointe, yPointe, couleur, true);
}

void dessinerFlamme(bool couchee) {
  // La pointe bouge un peu à chaque image, beaucoup quand on souffle
  int pointe = random(moitie(-u), moitie(u) + 1);
  if (couchee) {
    pointe += 3 * u;
  }
  int base = hautCire - u;
  dessinerGoutte(base - u, 3 * u / 2, cx + pointe, base - 6 * u, STEAMI_RED);
  dessinerGoutte(base - u / 2, u, cx + moitie(pointe), base - 4 * u, STEAMI_YELLOW);
  ecran.circle(cx, base - u / 4, u / 2, STEAMI_WHITE, true);
}

// Quatre ronds de plus en plus gros, une fois à droite, une fois à gauche.
void dessinerFumee() {
  for (int i = 0; i < 4; i++) {
    int y = hautCire - (2 + 2 * i + etape % 2) * u;
    int x = cx + moitie((i + etape) % 2 == 1 ? u : -u);
    ecran.circle(x, y, (i + 2) * u / 4, STEAMI_GRAY);
  }
}

void bruler(bool souffle) {
  imagesFortes = souffle ? imagesFortes + 1 : 0;
  dessinerFlamme(souffle);
  if (imagesFortes >= DUREE) {
    allumee = false;
    etape = 0;
    Serial.println("Éteinte");
  }
}

void fumer() {
  if (etape < 12) {
    dessinerFumee();
  } else {
    ecran.title("A : rallumer");
  }
  etape++;
}

void rallumer() {
  randomSeed(micros());  // l'instant de l'appui change à chaque fois
  allumee = true;
  imagesFortes = 0;
  Serial.println("Allumée");
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  micro.begin();
  u = ecran.width() / 24;
  cx = ecran.centerX();
  hautCire = ecran.centerY() + 2 * u;
  Serial.println("Souffler pour éteindre");
}

void loop() {
  bool souffle = micro.isLoud(SEUIL_DB);
  // Lu à chaque image : un appui flamme allumée est oublié
  bool appui = boutons.wasPressed(SteamiButton::A);
  dessinerCire();
  if (allumee) {
    bruler(souffle);
  } else {
    fumer();
    if (appui) {
      rallumer();
    }
  }
  ecran.show();
  delay(60);
}
