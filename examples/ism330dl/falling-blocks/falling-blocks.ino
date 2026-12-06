// Blocs qui tombent : un jeu de pièces qui tombent, joué en inclinant la carte.
//
// Des pièces de quatre carrés tombent dans une grille de COLS x ROWS cases. Incliner la carte à
// gauche ou à droite pour déplacer la pièce, la secouer (ou appuyer sur B) pour la tourner,
// appuyer sur A pour la lâcher d'un coup. Une ligne complète disparaît et rapporte des points ;
// toutes les 10 lignes, le niveau monte et les pièces tombent plus vite. Une copie sombre de la
// pièce montre où elle va se poser, et le panneau de droite donne le score (PTS), le niveau (NIV),
// les lignes faites (LIG) et la pièce suivante (SUI). Quand une nouvelle pièce n'a plus de place
// en haut, la partie est finie : B en lance une autre.
//
// Le même croquis tourne sur toutes les révisions : l'écran de 128 px à 16 niveaux de gris sur
// une V1a ou une V1b, l'écran couleur de 240 px sur une V1c. La mise en page est donnée en pixels
// d'un écran de 128 px et mise à l'échelle avec screen.u(), comme dans le programme MicroPython
// jumeau. L'accélération vient du pilote SteamiISM330DL, le dessin de SteamiScreen, les boutons de
// digitalRead(A_BUTTON) et digitalRead(B_BUTTON).
//
// Axes : écran vers le haut, l'accéléromètre lit y > 0 quand le bord droit descend (la convention
// de SteamiISM330DL::orientation()) ; la pièce va vers le bord le plus bas.
//
// screen.begin() vient en premier dans setup() : l'image de la V1c fait 115 200 octets d'un seul
// bloc, plus facile à obtenir tant que le tas est vide.
//
// Si l'ISM330DL ne répond pas, l'écran le dit et le croquis s'arrête.
// Reprend l'exemple FallingBlocks de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiISM330DL.h>
#include <SteamiScreen.h>

// --- Réglages -------------------------------------------------------------------------------

constexpr int8_t COLS = 10;
constexpr int8_t ROWS = 20;
constexpr int32_t CELL_128 = 5;              // taille d'une case en pixels de 128 px : 5 px sur 128, 9 px sur 240
constexpr int32_t GRID_X_128 = 25;           // coin haut gauche de la grille, en pixels de 128 px
constexpr int32_t GRID_Y_128 = 14;           // (centré pour l'écran rond)
constexpr float TILT_THRESHOLD_G = 0.35F;    // inclinaison qui déplace la pièce, en g
constexpr float SHAKE_THRESHOLD_G = 1.8F;    // accélération d'une secousse, en g
constexpr uint32_t MOVE_DELAY_MS = 180;      // temps entre deux déplacements latéraux
constexpr uint32_t SHAKE_COOLDOWN_MS = 400;  // temps entre deux rotations
constexpr uint32_t FALL_START_MS = 600;      // temps entre deux pas vers le bas au niveau 1
constexpr uint32_t FALL_STEP_MS = 50;        // le pas raccourcit de cette valeur à chaque niveau
constexpr uint32_t FALL_MIN_MS = 100;        // le pas le plus court
constexpr uint32_t LOOP_MS = 30;             // pause entre deux images

// --------------------------------------------------------------------------------------------

// Couleurs (RVB, en niveaux de gris sur l'écran de 128 px).
constexpr SteamiRgb COL_BG = STEAMI_BLACK;
constexpr SteamiRgb COL_BORDER = STEAMI_GRAY;
constexpr SteamiRgb COL_TEXT = STEAMI_WHITE;
constexpr SteamiRgb COL_VALUE = STEAMI_LIGHT;
constexpr SteamiRgb COL_GHOST = STEAMI_GRID_DARK;  // niveau de gris 3 sur 15

// Couleurs des pièces, dans l'ordre de PIECES (barre, carré, bosse, marche droite, marche gauche,
// crochet gauche, crochet droit), après un 0 inutilisé (une case vide). Ce sont toutes des entrées
// de la palette de 16 couleurs de la V1c, donc le jumeau MicroPython montre les mêmes couleurs ;
// sur l'écran de 128 px, ce sont les niveaux de gris 10, 12, 14, 8, 6, 15 et 9.
constexpr SteamiRgb ORANGE(255, 165, 0);
constexpr SteamiRgb MAGENTA(255, 85, 255);
const SteamiRgb PIECE_COLORS[] = {STEAMI_BLACK, ORANGE,      STEAMI_GREEN, STEAMI_YELLOW,
                 STEAMI_RED,   STEAMI_BLUE, STEAMI_WHITE, MAGENTA};

// Pièces de quatre carrés. Chaque rotation donne la (ligne, colonne) de ses quatre carrés ; une
// pièce a 1, 2 ou 4 rotations.
constexpr uint8_t PIECE_COUNT = 7;
constexpr uint8_t MAX_ROTATIONS = 4;
constexpr uint8_t ROTATIONS[PIECE_COUNT] = {2, 1, 4, 2, 2, 4, 4};
constexpr int8_t PIECES[PIECE_COUNT][MAX_ROTATIONS][4][2] = {
  // Barre : quatre carrés alignés.
  {{{0, 0}, {0, 1}, {0, 2}, {0, 3}}, {{0, 0}, {1, 0}, {2, 0}, {3, 0}}},
  // Carré : deux sur deux.
  {{{0, 0}, {0, 1}, {1, 0}, {1, 1}}},
  // Bosse : trois alignés, un au-dessus du milieu.
  {{{0, 1}, {1, 0}, {1, 1}, {1, 2}},
  {{0, 0}, {1, 0}, {2, 0}, {1, 1}},
  {{1, 0}, {1, 1}, {1, 2}, {0, 1}},
  {{0, 1}, {1, 1}, {2, 1}, {1, 0}}},
  // Marche droite : deux et deux, la paire du haut décalée à droite.
  {{{0, 1}, {0, 2}, {1, 0}, {1, 1}}, {{0, 0}, {1, 0}, {1, 1}, {2, 1}}},
  // Marche gauche : deux et deux, la paire du haut décalée à gauche.
  {{{0, 0}, {0, 1}, {1, 1}, {1, 2}}, {{0, 1}, {1, 0}, {1, 1}, {2, 0}}},
  // Crochet gauche : trois alignés, un au-dessus du bout gauche.
  {{{0, 0}, {1, 0}, {1, 1}, {1, 2}},
  {{0, 0}, {0, 1}, {1, 0}, {2, 0}},
  {{1, 0}, {1, 1}, {1, 2}, {0, 2}},
  {{0, 1}, {1, 1}, {2, 0}, {2, 1}}},
  // Crochet droit : trois alignés, un au-dessus du bout droit.
  {{{0, 2}, {1, 0}, {1, 1}, {1, 2}},
  {{0, 0}, {1, 0}, {2, 0}, {2, 1}},
  {{1, 0}, {1, 1}, {1, 2}, {0, 0}},
  {{0, 0}, {0, 1}, {1, 1}, {2, 1}}},
};

// Points pour 0 à 4 lignes faites d'un coup, multipliés par le niveau.
constexpr uint16_t ROW_POINTS[5] = {0, 100, 300, 500, 800};

SteamiScreen screen;
SteamiISM330DL imu(Steami.wire());  // le bus I2C interne de la carte

// Mise en page en pixels réels, calculée par layout().
int16_t cellPx = 0;
int16_t gridX = 0;
int16_t gridY = 0;

// --- État du jeu ----------------------------------------------------------------------------

uint8_t grid[ROWS][COLS];  // 0 : vide, sinon l'indice de la couleur dans PIECE_COLORS
uint32_t score = 0;
uint32_t level = 1;
uint32_t linesCleared = 0;
bool gameOver = false;

uint8_t pieceType = 0;
uint8_t pieceRot = 0;
int8_t pieceRow = 0;
int8_t pieceCol = 0;
uint8_t nextType = 0;

uint32_t lastFallMs = 0;
uint32_t lastMoveMs = 0;
uint32_t lastShakeMs = 0;
uint32_t fallIntervalMs = FALL_START_MS;

// --- Pièces ---------------------------------------------------------------------------------

// Le carré i (0 à 3) de la pièce `type` en rotation `rot`, à (row, col) de la grille.
int8_t cellRow(uint8_t type, uint8_t rot, uint8_t i, int8_t row) {
  return row + PIECES[type][rot % ROTATIONS[type]][i][0];
}

int8_t cellCol(uint8_t type, uint8_t rot, uint8_t i, int8_t col) {
  return col + PIECES[type][rot % ROTATIONS[type]][i][1];
}

bool inGrid(int8_t r, int8_t c) {
  return r >= 0 && r < ROWS && c >= 0 && c < COLS;
}

// Vrai quand la pièce courante tient à (row, col) en rotation rot : dans la grille, sur des cases
// vides.
bool validPos(int8_t row, int8_t col, uint8_t rot) {
  for (uint8_t i = 0; i < 4; i++) {
    const int8_t r = cellRow(pieceType, rot, i, row);
    const int8_t c = cellCol(pieceType, rot, i, col);
    if (!inGrid(r, c) || grid[r][c] != 0) {
      return false;
    }
  }
  return true;
}

void newPiece() {
  pieceType = nextType;
  nextType = random(PIECE_COUNT);
  pieceRot = 0;
  pieceRow = 0;
  pieceCol = COLS / 2 - 2;
  if (!validPos(pieceRow, pieceCol, pieceRot)) {
    gameOver = true;
  }
}

// Écrit la pièce courante dans la grille, supprime les lignes pleines et met le score à jour.
void lockPiece() {
  for (uint8_t i = 0; i < 4; i++) {
    const int8_t r = cellRow(pieceType, pieceRot, i, pieceRow);
    const int8_t c = cellCol(pieceType, pieceRot, i, pieceCol);
    if (inGrid(r, c)) {
      grid[r][c] = pieceType + 1;
    }
  }

  // Supprimer les lignes pleines : les lignes au-dessus de chacune descendent d'un cran.
  uint8_t cleared = 0;
  for (int8_t r = 0; r < ROWS; r++) {
    bool full = true;
    for (int8_t c = 0; c < COLS && full; c++) {
      full = grid[r][c] != 0;
    }
    if (!full) {
      continue;
    }
    for (int8_t above = r; above > 0; above--) {
      memcpy(grid[above], grid[above - 1], COLS);
    }
    memset(grid[0], 0, COLS);
    cleared++;
  }

  linesCleared += cleared;
  score += static_cast<uint32_t>(ROW_POINTS[cleared]) * level;
  level = linesCleared / 10 + 1;
  const uint32_t faster = (level - 1) * FALL_STEP_MS;
  fallIntervalMs = faster + FALL_MIN_MS < FALL_START_MS ? FALL_START_MS - faster : FALL_MIN_MS;
}

// La ligne où la pièce courante se poserait si elle était lâchée maintenant.
int8_t ghostRow() {
  int8_t r = pieceRow;
  while (validPos(r + 1, pieceCol, pieceRot)) {
    r++;
  }
  return r;
}

void rotatePiece() {
  const uint8_t newRot = (pieceRot + 1) % ROTATIONS[pieceType];
  if (validPos(pieceRow, pieceCol, newRot)) {
    pieceRot = newRot;
  }
}

// --- Dessin ---------------------------------------------------------------------------------

void layout() {
  cellPx = screen.u(CELL_128);
  gridX = screen.u(GRID_X_128);
  gridY = screen.u(GRID_Y_128);
}

void drawCell(int8_t row, int8_t col, SteamiRgb c) {
  screen.rect(gridX + col * cellPx, gridY + row * cellPx, cellPx - 1, cellPx - 1, c, true);
}

// Les carrés de la pièce courante à `row`, en couleur c.
void drawPiece(int8_t row, SteamiRgb c) {
  for (uint8_t i = 0; i < 4; i++) {
    const int8_t r = cellRow(pieceType, pieceRot, i, row);
    const int8_t cc = cellCol(pieceType, pieceRot, i, pieceCol);
    if (inGrid(r, cc)) {
      drawCell(r, cc, c);
    }
  }
}

// s centré sur la largeur de l'écran, son haut à y128, en pixels de 128 px.
void drawTextCentered(const char* s, int32_t y128, SteamiRgb c) {
  int16_t x = screen.width() / 2 - screen.textWidth(s) / 2;
  if (x < 0) {
    x = 0;
  }
  screen.text(s, x, screen.u(y128), c);
}

// Un libellé, et sa valeur 10 unités plus bas, à off128 unités sous y. Chaque position est mise à
// l'échelle une seule fois d'après son total en pixels de 128 px, comme dans le jumeau MicroPython
// (u(25) + u(10) peut différer de u(35)).
void drawLabelValue(const char* label, uint32_t value, int16_t x, int16_t y, int32_t off128) {
  char text[12];
  snprintf(text, sizeof(text), "%lu", static_cast<unsigned long>(value));
  text[5] = '\0';  // 5 chiffres au plus tiennent à côté de la grille
  screen.text(label, x, y + screen.u(off128), COL_TEXT);
  screen.text(text, x, y + screen.u(off128 + 10), COL_VALUE);
}

void drawGame() {
  screen.clear(COL_BG);

  // Bord de la grille.
  screen.rect(gridX - 1, gridY - 1, COLS * cellPx + 2, ROWS * cellPx + 2, COL_BORDER);

  // Cases posées.
  for (int8_t r = 0; r < ROWS; r++) {
    for (int8_t c = 0; c < COLS; c++) {
      if (grid[r][c] != 0) {
        drawCell(r, c, PIECE_COLORS[grid[r][c]]);
      }
    }
  }

  // Où la pièce va se poser, puis la pièce.
  const int8_t landing = ghostRow();
  if (landing != pieceRow) {
    drawPiece(landing, COL_GHOST);
  }
  drawPiece(pieceRow, PIECE_COLORS[pieceType + 1]);

  // Panneau d'information à droite (décalages en pixels de 128 px).
  const int16_t px = gridX + COLS * cellPx + screen.u(4);
  const int16_t py = gridY;
  drawLabelValue("PTS", score, px, py, 0);
  drawLabelValue("NIV", level, px, py, 25);
  drawLabelValue("LIG", linesCleared, px, py, 50);

  // Pièce suivante, avec des carrés plus petits.
  screen.text("SUI", px, py + screen.u(75), COL_TEXT);
  for (uint8_t i = 0; i < 4; i++) {
    const int16_t nx = px + cellCol(nextType, 0, i, 0) * (cellPx - 1);
    const int16_t ny = py + screen.u(85) + cellRow(nextType, 0, i, 0) * (cellPx - 1);
    screen.rect(nx, ny, cellPx - 2, cellPx - 2, PIECE_COLORS[nextType + 1], true);
  }

  screen.show();  // une image à la fois : pas de scintillement
}

void drawStart() {
  screen.clear();
  drawTextCentered("BLOCS TOMBANTS", 22, STEAMI_WHITE);
  drawTextCentered("Pencher=bouger", 45, STEAMI_LIGHT);
  drawTextCentered("Secouer=tourner", 57, STEAMI_LIGHT);
  drawTextCentered("B=tourner", 69, STEAMI_LIGHT);
  drawTextCentered("A=lacher", 81, STEAMI_LIGHT);
  drawTextCentered("A pour jouer", 102, STEAMI_DARK);
  screen.show();
}

void drawGameOver() {
  char line[16];
  snprintf(line, sizeof(line), "PTS:%lu", static_cast<unsigned long>(score));

  screen.clear();
  drawTextCentered("FIN DE", 45, STEAMI_WHITE);
  drawTextCentered("PARTIE", 57, STEAMI_WHITE);
  drawTextCentered(line, 75, STEAMI_LIGHT);
  drawTextCentered("B=rejouer", 95, STEAMI_DARK);
  screen.show();
}

void stopWithError(const char* message) {
  Serial.println(message);
  screen.clear();
  screen.title("Blocs tombants");
  screen.subtitle("ISM330DL", "absent", STEAMI_RED);
  screen.show();
  while (true) {
    delay(1000);
  }
}

// --- Jeu ------------------------------------------------------------------------------------

bool pressed(uint8_t pin) {
  return digitalRead(pin) == LOW;
}

// Attend que le bouton soit appuyé, puis un peu plus pour que l'appui ne compte pas deux fois.
void waitForPress(uint8_t pin) {
  while (!pressed(pin)) {
    delay(50);
  }
  delay(200);
}

void resetGame() {
  memset(grid, 0, sizeof(grid));
  score = 0;
  level = 1;
  linesCleared = 0;
  gameOver = false;
  fallIntervalMs = FALL_START_MS;
  nextType = random(PIECE_COUNT);
  newPiece();
  lastFallMs = millis();
  lastMoveMs = millis();
  lastShakeMs = millis();
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attendre jusqu'à 2 s un moniteur branché — sur le CDC USB de la STeaMi,
    // !Serial reste vrai tant que l'hôte n'a pas énuméré la carte.
  }

  screen.begin();  // en premier : voir la note sur l'image en tête de fichier
  layout();

  pinMode(A_BUTTON, INPUT_PULLUP);
  pinMode(B_BUTTON, INPUT_PULLUP);

  if (!imu.begin()) {
    stopWithError("ISM330DL absent.");
  }

  drawStart();
  waitForPress(A_BUTTON);
  randomSeed(micros());  // l'instant de l'appui change à chaque partie : d'autres pièces

  resetGame();
}

void loop() {
  const uint32_t now = millis();

  if (gameOver) {
    drawGameOver();
    waitForPress(B_BUTTON);
    resetGame();
    return;
  }

  SteamiISM330DL::Vector3 a{};
  if (imu.accelerationG(a)) {
    // Secousse : tourner la pièce.
    const float magnitude = sqrtf(a.x * a.x + a.y * a.y + a.z * a.z);
    if (magnitude > SHAKE_THRESHOLD_G && now - lastShakeMs > SHAKE_COOLDOWN_MS) {
      rotatePiece();
      lastShakeMs = now;
    }

    // Inclinaison : déplacer la pièce vers le bord le plus bas.
    if (now - lastMoveMs > MOVE_DELAY_MS) {
      if (a.y > TILT_THRESHOLD_G) {
        if (validPos(pieceRow, pieceCol + 1, pieceRot)) {
          pieceCol++;
        }
        lastMoveMs = now;
      } else if (a.y < -TILT_THRESHOLD_G) {
        if (validPos(pieceRow, pieceCol - 1, pieceRot)) {
          pieceCol--;
        }
        lastMoveMs = now;
      }
    }
  }

  // A : lâcher la pièce d'un coup.
  if (pressed(A_BUTTON)) {
    pieceRow = ghostRow();
    lockPiece();
    newPiece();
    lastFallMs = now;
    delay(150);
  }

  // B : tourner la pièce.
  if (pressed(B_BUTTON) && now - lastShakeMs > SHAKE_COOLDOWN_MS) {
    rotatePiece();
    lastShakeMs = now;
    delay(150);
  }

  // La pièce descend d'une ligne, ou se pose quand elle ne peut plus.
  if (now - lastFallMs > fallIntervalMs) {
    if (validPos(pieceRow + 1, pieceCol, pieceRot)) {
      pieceRow++;
    } else {
      lockPiece();
      newPiece();
    }
    lastFallMs = now;
  }

  drawGame();
  delay(LOOP_MS);
}
