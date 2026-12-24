// Télécran Jacdac : le jouet à dessin, avec deux curseurs identiques. L'un
// déplace le crayon de gauche à droite, l'autre de haut en bas, et le trait
// reste sur l'écran. La feuille est tout l'écran rond : au bord, le crayon suit
// le cercle. Le bouton carré efface le dessin.
//
// Le croquis n'envoie à l'écran (showRows) que les lignes du nouveau trait.
// Envoyer l'image complète prendrait plus de temps, et le crayon serait en
// retard sur la main.
//
// Les deux curseurs sont pareils : au démarrage, le croquis demande de bouger
// celui qui servira à l'horizontale, puis l'autre. choose() attache chaque
// objet au curseur que l'on a touché, quel que soit l'ordre des modules sur le
// câble.
//
// Matériel : deux modules Slider et un module Keycap Button de KittenBot,
// branchés sur le connecteur Jacdac de la carte.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacSlider horizontal;
JacdacSlider vertical;
JacdacKeycapButton bouton;

struct Place {
  int x, y;  // en pixels
};

// La feuille suit la taille de l'écran : setup() calcule ces deux dimensions.
int centre;
int rayon;

Place crayon;              // le bout du trait
bool dessinVierge = true;  // le crayon n'est pas encore posé sur la feuille

void consigne(const char* sens) {
  ecran.clear();
  ecran.title("TÉLÉCRAN");
  ecran.subtitle("Bouger le curseur", sens, STEAMI_WHITE);
  ecran.show();
}

void feuilleBlanche() {
  ecran.clear();
  ecran.circle(centre, centre, centre - 1, STEAMI_DARK);
  ecran.show();
  dessinVierge = true;
}

// La place du crayon, en pixels, pour deux positions de 0 à 100
Place placer(float px, float py) {
  int x = (int)((px - 50) * rayon / 50);
  int y = (int)((py - 50) * rayon / 50);
  // La moitié de la hauteur du disque, à cette place
  int bord = (int)sqrtf(rayon * rayon - x * x);
  Place place;
  place.x = centre + x;
  place.y = centre + constrain(y, -bord, bord);
  return place;
}

// Trace le trait jusqu'à une nouvelle place et n'envoie que ses lignes.
void tracerJusqua(Place place) {
  if (dessinVierge) {  // le premier point : le trait commence ici
    dessinVierge = false;
    crayon = place;
  } else if (place.x == crayon.x && place.y == crayon.y) {
    return;  // le crayon n'a pas bougé
  }
  ecran.line(crayon.x, crayon.y, place.x, place.y, STEAMI_YELLOW);
  int haut = min(crayon.y, place.y);
  ecran.showRows(haut, abs(place.y - crayon.y) + 1);
  crayon = place;
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  centre = ecran.width() / 2;
  rayon = centre - 3;  // tout l'écran rond, à l'intérieur de son bord
  consigne("horizontal");
  horizontal.choose("Bouger le curseur horizontal");
  consigne("vertical");
  vertical.choose("Bouger le curseur vertical");
  feuilleBlanche();
}

void loop() {
  if (bouton.wasPressed()) {
    feuilleBlanche();
  }
  float px = horizontal.position();
  float py = vertical.position();
  if (!isnan(px) && !isnan(py)) {  // NAN si un curseur est débranché
    tracerJusqua(placer(px, py));
  }
  delay(5);
}
