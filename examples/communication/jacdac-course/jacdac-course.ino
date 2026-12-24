// Course à deux joueurs Jacdac : le joueur rouge tape sur le bouton carré, le
// joueur bleu appuie sur le bouton rotatif. Après le compte à rebours, chaque
// appui fait avancer la lumière du joueur sur l'anneau de LED et sa barre sur
// l'écran. Le premier à 30 appuis gagne. Un appui de l'un ou de l'autre relance
// une course.
//
// Matériel : les modules Keycap Button, Rotary Button et RGB Ring du kit
// Jacdac A de KittenBot, branchés sur le connecteur Jacdac de la carte. Les
// câbles permettent d'écarter les joueurs.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacKeycapButton rouge;
JacdacRotaryButton bleu;
JacdacRgbRing anneau;

const int NB_LED = 8;    // LED de l'anneau du kit A
const int ARRIVEE = 30;  // appuis pour gagner

const int NB_NOTES = 4;
const int VICTOIRE[NB_NOTES] = {523, 659, 784, 1047};  // do, mi, sol, do

int appuisRouge = 0;
int appuisBleu = 0;

// La lumière de chaque joueur sur l'anneau, violette quand ils sont côte à côte
void piste() {
  for (int i = 0; i < NB_LED; i++) {
    int r = i == appuisRouge % NB_LED ? 255 : 0;
    int b = i == appuisBleu % NB_LED ? 255 : 0;
    anneau.setPixel(i, r, 0, b);
  }
  anneau.show();
}

// La barre d'un joueur : elle est pleine à l'arrivée.
void barre(int numero, int appuis, SteamiRgb couleur) {
  int largeur = ecran.width() * 2 / 3;
  int hauteur = ecran.height() / 10;
  int x = (ecran.width() - largeur) / 2;
  int y = ecran.height() * (2 + numero) / 5;
  int remplie = largeur * min(appuis, ARRIVEE) / ARRIVEE;
  ecran.rect(x, y, largeur, hauteur, couleur);
  ecran.rect(x, y, remplie, hauteur, couleur, true);
}

void afficher(const char* message) {
  ecran.clear();
  ecran.title("COURSE");
  barre(0, appuisRouge, STEAMI_RED);
  barre(1, appuisBleu, STEAMI_BLUE);
  ecran.subtitle(message, STEAMI_WHITE);
  ecran.show();
}

void compteARebours() {
  for (int nombre = 3; nombre > 0; nombre--) {
    ecran.clear();
    ecran.value(nombre, nullptr, SteamiAt::CENTER, "Prêts ?");
    ecran.show();
    tone(SPEAKER, 440, 150);
    delay(1000);
  }
  tone(SPEAKER, 880, 400);
}

void courir() {
  rouge.getPresses();  // un appui avant le départ ne compte pas
  bleu.getPresses();
  appuisRouge = 0;
  appuisBleu = 0;
  while (appuisRouge < ARRIVEE && appuisBleu < ARRIVEE) {
    appuisRouge += rouge.getPresses();  // les appuis depuis la dernière lecture
    appuisBleu += bleu.getPresses();
    piste();
    afficher("Partez !");
  }
}

// Si les deux arrivent dans la même lecture avec autant d'appuis, rouge gagne.
void feterLeGagnant() {
  if (appuisRouge >= appuisBleu) {
    anneau.fill(255, 0, 0);
    afficher("ROUGE GAGNE");
  } else {
    anneau.fill(0, 0, 255);
    afficher("BLEU GAGNE");
  }
  for (int i = 0; i < NB_NOTES; i++) {
    tone(SPEAKER, VICTOIRE[i], 150);
    delay(160);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  // Chercher les modules maintenant : cela prend plus d'une demi-seconde. Au
  // départ de la course, les premiers appuis seraient perdus.
  rouge.isConnected();
  bleu.isConnected();
  anneau.isConnected();
}

// Une course
void loop() {
  compteARebours();
  courir();
  feterLeGagnant();
  delay(1000);
  rouge.wasPressed();  // oublier les appuis faits après l'arrivée
  bleu.wasPressed();
  while (!rouge.wasPressed() && !bleu.wasPressed()) {
    delay(50);
  }
}
