// Snake dans un cercle : le serpent avance sur une grille de 32 x 32 cases,
// limitée au disque de l'écran rond. A le fait tourner à droite, B à gauche.
// Il mange les pommes rouges et grandit ; il perd s'il touche son corps ou
// le bord du cercle. MENU démarre la partie et la relance après le game over.
//
// Portage Arduino du programme MicroPython activites/snake de
// steamicc/micropython-steami-sample (main.py).
// Différences avec l'original :
// - un appui sur A ou B tourne une seule fois, même si le bouton reste
//   enfoncé (l'original tournait à chaque image tant que le bouton était tenu) ;
// - le serpent peut entrer dans la case que sa queue quitte au même moment,
//   et la première pomme n'apparaît jamais sous la tête (deux petits bogues
//   de l'original) ;
// - si le serpent remplit tout le cercle, la partie s'arrête (l'original
//   cherchait sans fin une place pour la pomme) ;
// - le hasard part de micros() au premier appui sur MENU : sans graine,
//   random() rejouerait toujours la même partie.
//
// Le jeu calcule sur une grille de 128 px (cases de 4) ; à l'écran, une case
// fait 4 pixels sur l'écran de 128 px (V1a/V1b) et 7 sur l'écran rond de
// 240 px (V1c), et la grille est centrée.

#include <SteamiScreen.h>
#include <SteamiButtons.h>

SteamiScreen ecran;
SteamiButtons boutons;

const int GRID_SIZE = 4;                // taille d'une case, en unités de 128 px
const int CENTER_X = 64;
const int CENTER_Y = 64;
const int RADIUS = 64;                  // rayon du cercle
const int GRID_WIDTH = 128 / GRID_SIZE;
const int GRID_HEIGHT = 128 / GRID_SIZE;
const int MAX_CASES = GRID_WIDTH * GRID_HEIGHT;
const unsigned long VITESSE_MS = 150;   // durée d'une image : vitesse du jeu

// Directions dans le sens des aiguilles d'une montre : A passe à la suivante
// (tourne à droite), B à la précédente (tourne à gauche).
const int DX[4] = {1, 0, -1, 0};        // droite, bas, gauche, haut
const int DY[4] = {0, 1, 0, -1};
const int RIGHT = 0;

int cell = 0;                           // côté d'une case en pixels réels
int originX = 0;                        // coin de la grille sur l'écran
int originY = 0;

// Le serpent, de la tête à la queue, dans un tableau circulaire
uint8_t serpentX[MAX_CASES];
uint8_t serpentY[MAX_CASES];
int teteIndex = 0;
int longueur = 0;

int casesCercle = 0;                    // nombre de cases dans le cercle

// Vérifie si la case est dans le cercle
bool inCircle(int x, int y) {
  int px = x * GRID_SIZE + GRID_SIZE / 2;
  int py = y * GRID_SIZE + GRID_SIZE / 2;
  int dx = px - CENTER_X;
  int dy = py - CENTER_Y;
  return dx * dx + dy * dy <= RADIUS * RADIUS;
}

// Dessine une case si elle est dans le cercle
void drawCell(int x, int y, SteamiRgb couleur) {
  if (inCircle(x, y)) {
    ecran.rect(originX + x * cell, originY + y * cell, cell, cell, couleur, true);
  }
}

// La case n° i du serpent (0 : la tête)
int caseDuSerpent(int i) {
  return (teteIndex + i) % MAX_CASES;
}

// Vrai si (x, y) est l'une des n premières cases du serpent
bool dansSerpent(int x, int y, int n) {
  for (int i = 0; i < n; i++) {
    int c = caseDuSerpent(i);
    if (serpentX[c] == x && serpentY[c] == y) {
      return true;
    }
  }
  return false;
}

// Attendre un appui sur MENU (un appui fait avant ne compte pas)
void waitForMenu() {
  while (boutons.waitForPress() != SteamiButton::MENU) {
  }
}

// Ecran de menu
void menuScreen() {
  ecran.clear();
  ecran.text("SERPENT ROND", SteamiAt::CENTER, STEAMI_WHITE);
  ecran.subtitle("MENU : jouer", "A/B : tourner", STEAMI_LIGHT);
  ecran.show();
  waitForMenu();
}

// Nouvelle pomme dans le cercle, hors du serpent
void nouvellePomme(int& pommeX, int& pommeY) {
  do {
    pommeX = random(0, GRID_WIDTH);     // comme random.randint(0, GRID_WIDTH - 1)
    pommeY = random(0, GRID_HEIGHT);
  } while (!inCircle(pommeX, pommeY) || dansSerpent(pommeX, pommeY, longueur));
}

// Ecran de jeu : rend le score à la fin de la partie
int gameScreen() {
  // Initialisation du serpent
  teteIndex = 0;
  longueur = 1;
  serpentX[0] = GRID_WIDTH / 2;
  serpentY[0] = GRID_HEIGHT / 2;
  int direction = RIGHT;

  int pommeX;
  int pommeY;
  nouvellePomme(pommeX, pommeY);

  int score = 0;
  char texte[12];

  while (true) {
    ecran.clear();

    // Lecture des boutons : un appui, un quart de tour
    bool appuiA = boutons.wasPressed(SteamiButton::A);
    bool appuiB = boutons.wasPressed(SteamiButton::B);
    if (appuiA) {
      direction = (direction + 1) % 4;
    } else if (appuiB) {
      direction = (direction + 3) % 4;
    }

    // Déplacement du serpent
    int teteX = serpentX[teteIndex] + DX[direction];
    int teteY = serpentY[teteIndex] + DY[direction];
    bool mange = (teteX == pommeX && teteY == pommeY);

    // Collision avec soi-même ou sortie du cercle ? Si le serpent ne mange
    // pas, sa queue libère sa case à ce tour : elle ne compte pas.
    int corps = mange ? longueur : longueur - 1;
    if (!inCircle(teteX, teteY) || dansSerpent(teteX, teteY, corps)) {
      return score;                     // partie perdue
    }

    // Ajout de la nouvelle tête ; sans pomme, la queue s'en va
    teteIndex = (teteIndex + MAX_CASES - 1) % MAX_CASES;
    serpentX[teteIndex] = teteX;
    serpentY[teteIndex] = teteY;
    if (mange) {
      longueur++;
      score++;
      if (longueur >= casesCercle) {
        return score;                   // plus de place pour une pomme
      }
      nouvellePomme(pommeX, pommeY);
    }

    // Score (en bas, dans le cercle : tracé en premier et en gris foncé,
    // le serpent et la pomme passent par-dessus)
    snprintf(texte, sizeof(texte), "%d", score);
    ecran.text(texte, SteamiAt::S, STEAMI_DARK);

    // Dessine le serpent
    for (int i = 0; i < longueur; i++) {
      int c = caseDuSerpent(i);
      drawCell(serpentX[c], serpentY[c], STEAMI_WHITE);
    }

    // Dessine la pomme
    drawCell(pommeX, pommeY, STEAMI_RED);

    ecran.show();
    delay(VITESSE_MS);
  }
}

void gameOverScreen(int score) {
  char texte[20];
  ecran.clear();
  ecran.text("PERDU !", SteamiAt::N, STEAMI_WHITE);
  snprintf(texte, sizeof(texte), "Score : %d", score);
  ecran.text(texte, SteamiAt::CENTER, STEAMI_WHITE);
  // 15 caractères ne tiennent pas sur une ligne de l'écran rond de 240 px
  ecran.subtitle("MENU pour", "rejouer", STEAMI_LIGHT);
  ecran.show();
  waitForMenu();
}

void setup() {
  Serial.begin(115200);
  // Écran : SSD1327 sur V1a/V1b, GC9A01 sur V1c. begin() le plus tôt
  // possible : la mémoire de l'image est réservée à ce moment.
  if (!ecran.begin()) {
    Serial.print("Erreur: ");
    Serial.println(ecran.error());
  }
  boutons.begin();

  // Une case fait cell pixels réels, la grille est centrée
  cell = ecran.width() / GRID_WIDTH;
  originX = (ecran.width() - GRID_WIDTH * cell) / 2;
  originY = (ecran.height() - GRID_HEIGHT * cell) / 2;

  for (int y = 0; y < GRID_HEIGHT; y++) {
    for (int x = 0; x < GRID_WIDTH; x++) {
      if (inCircle(x, y)) {
        casesCercle++;
      }
    }
  }

  menuScreen();
  randomSeed(micros());                 // le moment du premier appui sur MENU
}

void loop() {
  int score = gameScreen();
  gameOverScreen(score);
}
