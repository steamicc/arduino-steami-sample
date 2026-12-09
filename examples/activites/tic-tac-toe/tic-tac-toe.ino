// Puissance 4 dans un cercle, pour deux joueurs : Croix (rouge) contre Rond
// (jaune), sur un plateau de 7 colonnes et 6 lignes. A déplace le curseur de
// colonne vers la droite, B vers la gauche, MENU lâche le jeton. Le premier
// qui aligne 4 jetons (ligne, colonne ou diagonale) gagne. MENU démarre la
// partie et la relance.
//
// Portage Arduino du programme MicroPython activites/tic-tac-toe de
// steamicc/micropython-steami-sample (main.py) : malgré son nom,
// c'est un Puissance 4, et le croquis garde le nom du programme d'origine.
// Différences avec l'original :
// - MENU sur une colonne pleine ne pose rien et laisse la main au même
//   joueur (l'original passait le tour) ;
// - un plateau plein sans vainqueur finit la partie sur « Égalité ! »
//   (l'original restait bloqué) ;
// - un appui compte une fois, même si le bouton reste enfoncé : l'appui qui
//   démarre la partie ne lâche plus de jeton, et celui du coup gagnant ne
//   saute plus l'écran du vainqueur.
//
// Une case fait 12 pixels sur l'écran de 128 px (V1a/V1b) et 22 sur l'écran
// rond de 240 px (V1c) ; les traits font k pixels (1 ou 2).

#include <SteamiScreen.h>
#include <SteamiButtons.h>

SteamiScreen ecran;
SteamiButtons boutons;

// --- Constantes ---
const int GRID_COLS = 7;
const int GRID_ROWS = 6;
const int PLAYER_CROSS = 1;
const int PLAYER_CIRCLE = 2;
const int DRAW = 3;                     // match nul : plateau plein, pas de vainqueur

int cellSize = 12;                      // pixels par case (12 sur 128 px, 22 sur 240 px)
int centerX = 64;
int centerY = 64;
int radius = 64;
int stroke = 1;                         // épaisseur des traits : 1 sur 128 px, 2 sur 240 px

// Coordonnées du plateau centré
int offsetX = 0;
int offsetY = 0;

int board[GRID_ROWS][GRID_COLS];

// --- Fonctions utilitaires ---

// Convertit une longueur en unités de 128 px en pixels réels
int u(int v) {
  return v * ecran.width() / 128;
}

// Attendre un appui sur MENU (un appui fait avant ne compte pas)
void waitForMenu() {
  while (boutons.waitForPress() != SteamiButton::MENU) {
  }
}

bool inCircle(int px, int py) {
  int dx = px - centerX;
  int dy = py - centerY;
  return dx * dx + dy * dy <= radius * radius;
}

void drawCell(int x, int y, int player) {
  int px = offsetX + x * cellSize;
  int py = offsetY + y * cellSize;
  if (!inCircle(px + cellSize / 2, py + cellSize / 2)) {
    return;
  }
  int end = cellSize - 1;
  if (player == PLAYER_CROSS) {
    // stroke diagonales parallèles, dans la case
    for (int d = 0; d < stroke; d++) {
      ecran.line(px + d, py, px + end, py + end - d, STEAMI_RED);
      ecran.line(px + d, py + end, px + end, py + d, STEAMI_RED);
    }
  } else if (player == PLAYER_CIRCLE) {
    // anneau de stroke pixels : disque plein, puis son intérieur effacé
    int r = cellSize / 2 - 1;
    int cx = px + cellSize / 2;
    int cy = py + cellSize / 2;
    ecran.circle(cx, cy, r, STEAMI_YELLOW, true);
    ecran.circle(cx, cy, r - stroke, STEAMI_BLACK, true);
  }
}

void drawCursor(int col) {
  int pyTop = offsetY - u(2);
  int pyBottom = offsetY + GRID_ROWS * cellSize + u(1);
  for (int i = 0; i < cellSize; i++) {
    int px = offsetX + col * cellSize + i;
    // traits de stroke pixels : vers le haut au-dessus du plateau,
    // vers le bas en dessous
    if (inCircle(px, pyTop)) {
      ecran.rect(px, pyTop - stroke + 1, 1, stroke, STEAMI_WHITE, true);
    }
    if (inCircle(px, pyBottom)) {
      ecran.rect(px, pyBottom, 1, stroke, STEAMI_WHITE, true);
    }
  }
}

void drawNumbers() {
  // Chiffres de 8 pixels de large et textHeight() de haut (8x8 sur 128 px,
  // Spleen 8x16 sur 240 px), centrés sur leur case
  int digitH = ecran.textHeight();
  char num[2] = "1";
  // Colonnes (numéros en haut, à stroke pixels au-dessus du trait du curseur)
  int py = offsetY - u(2) - 2 * stroke + 1 - digitH;
  for (int col = 0; col < GRID_COLS; col++) {
    num[0] = '1' + col;
    int px = offsetX + col * cellSize + (cellSize - 8) / 2;
    ecran.text(num, px, py, STEAMI_WHITE);
  }
  // Lignes (numéros à gauche, à 2 x stroke pixels du plateau)
  int px = offsetX - 8 - 2 * stroke;
  for (int row = 0; row < GRID_ROWS; row++) {
    num[0] = '1' + row;
    py = offsetY + row * cellSize + (cellSize - digitH) / 2;
    ecran.text(num, px, py, STEAMI_WHITE);
  }
}

// Vrai si les 4 cases depuis (x, y) dans la direction (dx, dy) sont à player
bool aligned(int x, int y, int dx, int dy, int player) {
  for (int i = 0; i < 4; i++) {
    if (board[y + i * dy][x + i * dx] != player) {
      return false;
    }
  }
  return true;
}

int checkWinner() {
  for (int y = 0; y < GRID_ROWS; y++) {
    for (int x = 0; x < GRID_COLS; x++) {
      int player = board[y][x];
      if (player == 0) {
        continue;
      }
      // Horizontal
      if (x + 3 < GRID_COLS && aligned(x, y, 1, 0, player)) {
        return player;
      }
      // Vertical
      if (y + 3 < GRID_ROWS && aligned(x, y, 0, 1, player)) {
        return player;
      }
      // Diagonale vers le bas à droite
      if (x + 3 < GRID_COLS && y + 3 < GRID_ROWS && aligned(x, y, 1, 1, player)) {
        return player;
      }
      // Diagonale vers le haut à droite
      if (x + 3 < GRID_COLS && y - 3 >= 0 && aligned(x, y, 1, -1, player)) {
        return player;
      }
    }
  }
  return 0;
}

// Vrai si la ligne du haut est pleine : plus aucun jeton ne peut entrer
bool boardFull() {
  for (int x = 0; x < GRID_COLS; x++) {
    if (board[0][x] == 0) {
      return false;
    }
  }
  return true;
}

// --- Jeu ---

// Une partie : rend le vainqueur, ou DRAW pour un match nul
int gameScreen() {
  for (int y = 0; y < GRID_ROWS; y++) {
    for (int x = 0; x < GRID_COLS; x++) {
      board[y][x] = 0;
    }
  }
  int currentPlayer = PLAYER_CROSS;
  int cursorCol = 0;
  int winner = 0;

  while (!winner) {
    ecran.clear();

    // Affiche le plateau et les numéros
    drawNumbers();
    for (int y = 0; y < GRID_ROWS; y++) {
      for (int x = 0; x < GRID_COLS; x++) {
        drawCell(x, y, board[y][x]);
      }
    }

    // Affiche le curseur
    drawCursor(cursorCol);

    ecran.show();
    delay(50);

    // Lecture des boutons
    if (boutons.wasPressed(SteamiButton::A)) {
      cursorCol = (cursorCol + 1) % GRID_COLS;
    }
    if (boutons.wasPressed(SteamiButton::B)) {
      cursorCol = (cursorCol + GRID_COLS - 1) % GRID_COLS;
    }
    if (boutons.wasPressed(SteamiButton::MENU)) {
      // Pose le jeton dans la case libre la plus basse de la colonne
      for (int y = GRID_ROWS - 1; y >= 0; y--) {
        if (board[y][cursorCol] == 0) {
          board[y][cursorCol] = currentPlayer;
          winner = checkWinner();
          if (!winner && boardFull()) {
            winner = DRAW;
          }
          currentPlayer = (currentPlayer == PLAYER_CROSS) ? PLAYER_CIRCLE : PLAYER_CROSS;
          break;
        }
      }
    }
  }

  return winner;
}

void gameOverScreen(int winner) {
  ecran.clear();
  if (winner == PLAYER_CROSS) {
    ecran.text("Croix gagne !", SteamiAt::CENTER, STEAMI_WHITE);
  } else if (winner == PLAYER_CIRCLE) {
    ecran.text("Rond gagne !", SteamiAt::CENTER, STEAMI_WHITE);
  } else {
    ecran.text("Égalité !", SteamiAt::CENTER, STEAMI_WHITE);
  }
  // 15 caractères ne tiennent pas sur une ligne de l'écran rond de 240 px
  ecran.subtitle("MENU pour", "rejouer", STEAMI_LIGHT);
  ecran.show();
  waitForMenu();
}

void menuScreen() {
  ecran.clear();
  ecran.text("Puissance 4", SteamiAt::CENTER, STEAMI_WHITE);
  ecran.subtitle("MENU : jouer", STEAMI_LIGHT);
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

  cellSize = u(12);
  centerX = ecran.centerX();
  centerY = ecran.centerY();
  radius = ecran.radius();
  stroke = max(1, (ecran.width() + 64) / 128);
  offsetX = (ecran.width() - GRID_COLS * cellSize) / 2;
  offsetY = (ecran.height() - GRID_ROWS * cellSize) / 2;

  menuScreen();
}

void loop() {
  int winner = gameScreen();
  gameOverScreen(winner);
}
