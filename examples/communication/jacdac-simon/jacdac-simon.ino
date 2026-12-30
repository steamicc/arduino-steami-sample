// Simon Jacdac : le jeu de mémoire Simon sur l'anneau de LED, coupé en quatre
// quarts : rouge, vert, bleu et jaune, chacun avec sa note. La carte joue une
// séquence de couleurs, puis c'est au joueur de la rejouer : tourner le bouton
// rotatif allume le quart choisi, appuyer sur la molette le valide. Chaque
// manche réussie ajoute une couleur à la séquence. L'écran affiche la manche et
// à qui c'est le tour. Une erreur termine la partie ; un appui en relance une.
//
// Matériel : les modules Rotary Button et RGB Ring du kit Jacdac A de
// KittenBot, branchés sur le connecteur Jacdac de la carte. Un quart de tour de
// molette (5 crans) passe au quart suivant.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacRotaryButton molette;
JacdacRgbRing anneau;

const int NB_LED = 8;  // LED de l'anneau du kit A : 2 LED par quart
const int COULEURS[4][3] = {  // rouge, vert, bleu, jaune
  {255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 200, 0}
};
const int NOTES[4] = {330, 392, 523, 659};  // mi, sol, do, mi
const int AUCUN = -1;  // aucun quart choisi
const int MANCHES_MAX = 200;  // la séquence ne s'allonge plus après

int sequence[MANCHES_MAX];  // les quarts à rejouer
int manche = 0;             // le nombre de couleurs de la séquence

void demander(const char* nom) {
  ecran.clear();
  ecran.title("SIMON");
  ecran.subtitle("Brancher :", nom, STEAMI_WHITE);
  ecran.show();
}

// Attend la molette si elle est débranchée ; rend true s'il a fallu attendre.
bool attendreMolette() {
  if (molette.isConnected()) {
    return false;
  }
  demander("Bouton rotatif");
  while (!molette.isConnected()) {
    delay(200);
  }
  return true;
}

// La même chose pour l'anneau
bool attendreAnneau() {
  if (anneau.isConnected()) {
    return false;
  }
  demander("Anneau de LED");
  while (!anneau.isConnected()) {
    delay(200);
  }
  return true;
}

// Le quart choisi en plein, les autres à peine allumés
void allumer(int choisi) {
  for (int i = 0; i < NB_LED; i++) {
    int quart = i * 4 / NB_LED;
    int diviseur = 12;  // une couleur divisée par 12 est à peine allumée
    if (quart == choisi) {
      diviseur = 1;
    }
    int rouge = COULEURS[quart][0] / diviseur;
    int vert = COULEURS[quart][1] / diviseur;
    int bleu = COULEURS[quart][2] / diviseur;
    anneau.setPixel(i, rouge, vert, bleu);
  }
  anneau.show();
}

void afficher(int nombre, const char* message) {
  ecran.clear();
  ecran.title("SIMON");
  ecran.value(nombre, nullptr, SteamiAt::CENTER, "Manche", STEAMI_WHITE);
  ecran.subtitle(message, STEAMI_LIGHT);
  ecran.show();
}

// La carte montre la séquence, une couleur et sa note à la fois.
void jouerSequence() {
  for (int i = 0; i < manche; i++) {
    allumer(sequence[i]);
    tone(SPEAKER, NOTES[sequence[i]], 300);
    delay(400);
    allumer(AUCUN);
    delay(150);
  }
}

// Attend un appui sur la molette et rend le quart choisi.
int choixDuJoueur() {
  int quart = 0;
  while (!molette.wasPressed()) {
    if (attendreMolette()) {
      afficher(manche, "À toi");
    }
    float position = molette.position();
    if (!isnan(position)) {  // sans réponse, on garde le quart
      int crans = (int)position % 20;  // 20 crans par tour
      if (crans < 0) {                 // la molette peut compter sous zéro
        crans += 20;
      }
      quart = crans / 5;
    }
    allumer(quart);
    delay(30);
  }
  return quart;
}

// Le joueur rejoue la séquence ; rend false à la première erreur.
bool rejouerSequence() {
  for (int i = 0; i < manche; i++) {
    int quart = choixDuJoueur();
    tone(SPEAKER, NOTES[quart], 200);
    if (quart != sequence[i]) {
      return false;
    }
  }
  return true;
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  attendreMolette();
  attendreAnneau();
}

// Une partie
void loop() {
  manche = 0;
  bool perdu = false;
  while (!perdu) {
    if (manche < MANCHES_MAX) {
      randomSeed(micros());  // le moment dépend des modules, puis des appuis
      sequence[manche] = random(4);
      manche++;
    }
    afficher(manche, "Regarde");
    delay(600);
    jouerSequence();
    afficher(manche, "À toi");
    molette.wasPressed();  // oublier un appui fait pendant la séquence
    perdu = !rejouerSequence();
    delay(500);
  }
  anneau.fill(255, 0, 0);
  tone(SPEAKER, 150, 600);
  afficher(manche - 1, "Perdu ! Appuyer");  // les manches réussies
  while (!molette.wasPressed()) {
    if (attendreMolette()) {
      afficher(manche - 1, "Perdu ! Appuyer");
    }
    delay(50);
  }
}
