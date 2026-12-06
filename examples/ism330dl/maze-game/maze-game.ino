// Incliner la carte pour faire rouler une bille dans un labyrinthe, sur l'écran.
//
// Chaque manche dessine un nouveau labyrinthe tiré au hasard. La bille (BLANCHE) part du coin en
// haut à gauche et l'arrivée (VERTE) se trouve dans le coin en bas à droite. Incliner la carte :
// la bille roule d'une case vers le côté le plus bas toutes les MOVE_PERIOD_MS, tant que
// l'inclinaison dépasse TILT_THRESHOLD_G. À l'arrivée, l'écran donne un score : 1000 points pour
// le chemin le plus court, moins pour chaque pas en trop. Puis une nouvelle manche commence.
//
// Le même croquis tourne sur toutes les révisions : l'écran de 128 px à 16 niveaux de gris sur
// une V1a ou une V1b, l'écran couleur de 240 px sur une V1c. Le labyrinthe est dimensionné d'après
// screen.width(), dans le carré qui tient dans le panneau rond. L'accélération vient du pilote
// SteamiISM330DL ; le dessin, de SteamiScreen.
//
// Axes : écran vers le haut, l'accéléromètre lit x > 0 quand le bord du haut descend et y > 0
// quand le bord droit descend (la convention de SteamiISM330DL::orientation()).
//
// screen.begin() vient en premier dans setup() : l'image de la V1c fait 115 200 octets d'un seul
// bloc, plus facile à obtenir tant que le tas est vide.
//
// Si l'ISM330DL ne répond pas, l'écran le dit et le croquis s'arrête.
// Reprend l'exemple TiltMaze de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiISM330DL.h>
#include <SteamiScreen.h>

// --- Réglages -------------------------------------------------------------------------------

constexpr uint8_t MAZE_SIZE = 11;          // cases par côté, impair, 15 au plus
constexpr float TILT_THRESHOLD_G = 0.30F;  // inclinaison qui fait rouler la bille, en g
constexpr uint32_t MOVE_PERIOD_MS = 180;   // temps entre deux pas de la bille
constexpr uint32_t START_SCREEN_MS = 2000;
constexpr uint32_t WIN_SCREEN_MS = 4000;
constexpr int MAX_SCORE = 1000;

// --------------------------------------------------------------------------------------------

static_assert(MAZE_SIZE % 2 == 1 && MAZE_SIZE >= 5 && MAZE_SIZE <= 15,
       "MAZE_SIZE doit être impair, de 5 à 15");

constexpr uint8_t START_ROW = 1;
constexpr uint8_t START_COL = 1;
constexpr uint8_t GOAL_ROW = MAZE_SIZE - 2;
constexpr uint8_t GOAL_COL = MAZE_SIZE - 2;

SteamiScreen screen;
SteamiISM330DL imu(Steami.wire());  // le bus I2C interne de la carte

bool wall[MAZE_SIZE][MAZE_SIZE];  // vrai : un mur, faux : un chemin

int16_t cellPx = 0;   // côté d'une case, en pixels
int16_t originX = 0;  // coin haut gauche du labyrinthe sur l'écran
int16_t originY = 0;

uint8_t ballRow = START_ROW;
uint8_t ballCol = START_COL;
int steps = 0;
int bestSteps = 0;
uint32_t lastMoveMs = 0;

// --- Maze -----------------------------------------------------------------------------------

// Un labyrinthe parfait (un seul chemin entre deux cases) par parcours en profondeur, avec une
// pile explicite au lieu de la récursion. Les cases impaires sont des salles ; creuser ouvre le
// mur entre deux salles.
void generateMaze() {
  for (uint8_t r = 0; r < MAZE_SIZE; r++) {
    for (uint8_t c = 0; c < MAZE_SIZE; c++) {
      wall[r][c] = true;
    }
  }

  constexpr uint8_t ROOMS = (MAZE_SIZE / 2) * (MAZE_SIZE / 2);
  uint8_t stackRow[ROOMS];
  uint8_t stackCol[ROOMS];
  uint8_t depth = 0;

  wall[START_ROW][START_COL] = false;
  stackRow[depth] = START_ROW;
  stackCol[depth] = START_COL;
  depth++;

  const int8_t dRow[4] = {-2, 2, 0, 0};
  const int8_t dCol[4] = {0, 0, -2, 2};

  while (depth > 0) {
    const uint8_t row = stackRow[depth - 1];
    const uint8_t col = stackCol[depth - 1];

    // Les salles voisines pas encore visitées.
    uint8_t choices[4];
    uint8_t count = 0;
    for (uint8_t d = 0; d < 4; d++) {
      const int nr = row + dRow[d];
      const int nc = col + dCol[d];
      if (nr > 0 && nr < MAZE_SIZE - 1 && nc > 0 && nc < MAZE_SIZE - 1 && wall[nr][nc]) {
        choices[count++] = d;
      }
    }

    if (count == 0) {
      depth--;  // impasse : revenir en arrière
      continue;
    }

    const uint8_t d = choices[random(count)];
    const uint8_t nr = row + dRow[d];
    const uint8_t nc = col + dCol[d];
    wall[row + dRow[d] / 2][col + dCol[d] / 2] = false;
    wall[nr][nc] = false;
    stackRow[depth] = nr;
    stackCol[depth] = nc;
    depth++;
  }
}

// Longueur du plus court chemin du départ à l'arrivée, par parcours en largeur (chaque pas coûte
// 1). -1 quand l'arrivée est inaccessible.
int shortestPath() {
  constexpr uint16_t CELLS = MAZE_SIZE * MAZE_SIZE;
  uint8_t queue[CELLS];  // indice de case ligne * MAZE_SIZE + colonne
  int16_t dist[CELLS];
  for (uint16_t i = 0; i < CELLS; i++) {
    dist[i] = -1;
  }

  uint16_t head = 0;
  uint16_t tail = 0;
  const uint8_t start = START_ROW * MAZE_SIZE + START_COL;
  dist[start] = 0;
  queue[tail++] = start;

  const int8_t dRow[4] = {-1, 1, 0, 0};
  const int8_t dCol[4] = {0, 0, -1, 1};

  while (head < tail) {
    const uint8_t cell = queue[head++];
    const uint8_t row = cell / MAZE_SIZE;
    const uint8_t col = cell % MAZE_SIZE;
    if (row == GOAL_ROW && col == GOAL_COL) {
      return dist[cell];
    }
    for (uint8_t d = 0; d < 4; d++) {
      const uint8_t nr = row + dRow[d];  // le bord n'est que murs : aucune lecture hors du tableau
      const uint8_t nc = col + dCol[d];
      const uint8_t next = nr * MAZE_SIZE + nc;
      if (!wall[nr][nc] && dist[next] < 0) {
        dist[next] = dist[cell] + 1;
        queue[tail++] = next;
      }
    }
  }
  return -1;
}

int score() {
  if (bestSteps <= 0) {
    return 0;
  }
  if (steps <= bestSteps) {
    return MAX_SCORE;
  }
  return static_cast<int>(static_cast<long>(MAX_SCORE) * bestSteps / steps);
}

// --- Input ----------------------------------------------------------------------------------

// Essaie de faire rouler la bille d'une case vers le côté le plus bas. Rend vrai si elle a bougé.
bool rollBall() {
  SteamiISM330DL::Vector3 a{};
  if (!imu.accelerationG(a)) {
    return false;
  }

  // Vers le bas de la pente sur l'écran : à droite quand le bord droit est bas (y > 0), en haut
  // quand le bord du haut est bas (x > 0).
  const float downX = a.y;
  const float downY = -a.x;
  const bool xFirst = fabsf(downX) >= fabsf(downY);

  // L'axe le plus incliné d'abord ; si un mur le bloque, l'autre axe s'il est assez incliné aussi,
  // pour que la bille puisse glisser dans un couloir latéral.
  for (uint8_t pass = 0; pass < 2; pass++) {
    const bool alongX = (pass == 0) == xFirst;
    const float g = alongX ? downX : downY;
    if (fabsf(g) < TILT_THRESHOLD_G) {
      continue;
    }
    const int8_t step = g > 0 ? 1 : -1;
    const uint8_t nr = alongX ? ballRow : ballRow + step;
    const uint8_t nc = alongX ? ballCol + step : ballCol;
    if (!wall[nr][nc]) {
      ballRow = nr;
      ballCol = nc;
      return true;
    }
  }
  return false;
}

// --- Drawing --------------------------------------------------------------------------------

void layout() {
  // Le plus grand carré dans le panneau rond a pour côté rayon * racine de 2.
  const int16_t side = static_cast<int16_t>(screen.radius() * 1414L / 1000L);
  cellPx = side / MAZE_SIZE;
  const int16_t mazePx = cellPx * MAZE_SIZE;
  originX = screen.centerX() - mazePx / 2;
  originY = screen.centerY() - mazePx / 2;
}

void drawDisc(uint8_t row, uint8_t col, SteamiRgb c) {
  const int16_t r = cellPx / 2 - 1;
  screen.circle(originX + col * cellPx + cellPx / 2, originY + row * cellPx + cellPx / 2,
         r > 1 ? r : 1, c, true);
}

void drawMaze() {
  screen.clear();
  for (uint8_t r = 0; r < MAZE_SIZE; r++) {
    for (uint8_t c = 0; c < MAZE_SIZE; c++) {
      if (wall[r][c]) {
        screen.rect(originX + c * cellPx, originY + r * cellPx, cellPx, cellPx, STEAMI_BLUE,
              true);
      }
    }
  }
  drawDisc(GOAL_ROW, GOAL_COL, STEAMI_GREEN);
  drawDisc(ballRow, ballCol, STEAMI_WHITE);
  screen.show();  // une image à la fois : pas de scintillement
}

void showStart() {
  screen.clear();
  screen.title("LABYRINTHE");
  screen.face(SteamiFace::HAPPY);
  screen.subtitle("Incliner !");
  screen.show();
  delay(START_SCREEN_MS);
}

void showWin() {
  char line1[20];
  char line2[20];
  snprintf(line1, sizeof(line1), "Pas : %d", steps);
  snprintf(line2, sizeof(line2), "Meilleur : %d", bestSteps);

  screen.clear();
  screen.title("GAGNE !", STEAMI_GREEN);
  screen.value(score(), "pts");
  screen.subtitle(line1, line2);
  screen.show();
  delay(WIN_SCREEN_MS);
}

void stopWithError(const char* message) {
  Serial.println(message);
  screen.clear();
  screen.title("LABYRINTHE");
  screen.subtitle("ISM330DL", "absent", STEAMI_RED);
  screen.show();
  while (true) {
    delay(1000);
  }
}

// --- Game -----------------------------------------------------------------------------------

void newRound() {
  generateMaze();
  bestSteps = shortestPath();
  ballRow = START_ROW;
  ballCol = START_COL;
  steps = 0;

  Serial.print("Nouveau labyrinthe, chemin le plus court : ");
  Serial.print(bestSteps);
  Serial.println(" pas.");

  showStart();
  drawMaze();
  lastMoveMs = millis();
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attendre jusqu'à 2 s un moniteur branché — sur le CDC USB de la STeaMi,
    // !Serial reste vrai tant que l'hôte n'a pas énuméré la carte.
  }

  screen.begin();  // en premier : voir la note sur l'image en tête de fichier
  layout();

  if (!imu.begin()) {
    stopWithError("ISM330DL absent.");
  }

  // Un labyrinthe différent après chaque reset : mélanger les bits de poids faible de quelques
  // mesures brutes avec l'heure.
  uint32_t seed = micros();
  for (uint8_t i = 0; i < 8; i++) {
    SteamiISM330DL::RawVector raw{};
    imu.accelerationRaw(raw);
    seed = seed * 31U + static_cast<uint16_t>(raw.x ^ raw.y ^ raw.z);
    delay(10);
  }
  randomSeed(seed);

  newRound();
}

void loop() {
  if (millis() - lastMoveMs < MOVE_PERIOD_MS) {
    return;
  }
  lastMoveMs = millis();

  if (!rollBall()) {
    return;  // rien n'a changé : garder l'image à l'écran
  }
  steps++;
  drawMaze();

  if (ballRow == GOAL_ROW && ballCol == GOAL_COL) {
    Serial.print("Arrivée en ");
    Serial.print(steps);
    Serial.print(" pas, score ");
    Serial.println(score());
    showWin();
    newRound();
  }
}
