// Sous-menu ÉCRAN : quatre démos graphiques, TEXTE (les caractères ASCII en
// couleurs), GRIS (bandes de gris), ANIM (cube 3D qui tourne) et STEAMI (un
// visage dont le regard bouge) ; MENU quitte une démo (screen.py).
//
// Corrections : l'original attendait MENU en boucle active sans anti-rebond,
// ne voyait MENU qu'une fois par seconde dans STEAMI, et pouvait quitter une
// démo aussitôt entrée si MENU restait appuyé. Ici, chaque démo surveille
// SteamiButtons::wasPressed(MENU), qui ne compte qu'un nouvel appui.
// Dans la police Arduino, le caractère 127 de TEXTE est le signe degré « ° ».

#include "demo.h"

#include <math.h>

static const char* const SCREENS[] = {"TEXTE", "GRIS", "ANIM", "STEAMI", "QUITTER"};
static const int SCREEN_COUNT = sizeof SCREENS / sizeof SCREENS[0];

static bool menuPressed() {
  return buttons.wasPressed(SteamiButton::MENU);
}

static void exitDisplay() {
  while (!menuPressed()) {
    delay(10);
  }
}

static void displayText() {
  // Un glyphe fait 8 px de large et textHeight() px de haut (8x8 sur 128 px,
  // Spleen 8x16 sur 240 px). 12 colonnes x 8 lignes sur 128 px ; 16 colonnes
  // x 6 lignes sur 240 px, avec 4 px entre les colonnes et 2 px entre les
  // lignes. Le bloc reste dans l'écran rond.
  int f = k();
  int pad = 2 * (f - 1);
  int cellW = 8 + 2 * pad;
  int cellH = screen.textHeight() + pad;
  int cols = f == 1 ? 12 : 16;
  int rows = (96 + cols - 1) / cols;
  int x0 = (screen.width() - cols * cellW) / 2 + pad;
  int y0 = (screen.height() - rows * cellH) / 2;
  const SteamiRgb colors[] = {STEAMI_WHITE, STEAMI_LIGHT, STEAMI_GRAY, STEAMI_DARK,
                              STEAMI_GREEN, STEAMI_RED, STEAMI_BLUE, STEAMI_YELLOW};
  screen.clear();
  for (int i = 32; i < 128; i++) {
    int j = i - 32;
    int x = x0 + (j % cols) * cellW;
    int y = y0 + (j / cols) * cellH;
    char s[2] = {(char)i, '\0'};
    screen.text(s, x, y, colors[i % 8]);
  }
  screen.show();
  exitDisplay();
}

static void displayGray() {
  const SteamiRgb grays[] = {STEAMI_BLACK, STEAMI_DARK, STEAMI_GRAY, STEAMI_LIGHT, STEAMI_WHITE};
  const int n = 5;
  screen.clear();
  for (int r = 0; r < n; r++) {
    int y = r * screen.height() / n;
    int h = (r + 1) * screen.height() / n - y;
    screen.rect(0, y, screen.width(), h, grays[r], true);
  }
  screen.show();
  exitDisplay();
}

static void displayAnim() {
  const float size = u(700);
  const float width = screen.width();
  const float height = screen.height();

  const float d = 3;
  const float px[] = {-d, d, d, -d, -d, d, d, -d};
  const float py[] = {-d, -d, d, d, -d, -d, d, d};
  const float pz[] = {-d, -d, -d, -d, d, d, d, d};

  float p2x[8];
  float p2y[8];
  float r[3] = {0, 0, 0};

  while (!menuPressed()) {
    for (int a = 0; a < 3; a++) {
      r[a] += PI / 180.0f;  // un degré par image sur chaque axe
      if (r[a] >= 2 * PI) r[a] = 0;
    }

    for (int i = 0; i < 8; i++) {
      float px2 = px[i];
      float py2 = cosf(r[0]) * py[i] - sinf(r[0]) * pz[i];
      float pz2 = sinf(r[0]) * py[i] + cosf(r[0]) * pz[i];

      float px3 = cosf(r[1]) * px2 + sinf(r[1]) * pz2;
      float py3 = py2;
      float pz3 = -sinf(r[1]) * px2 + cosf(r[1]) * pz2;

      float ax = cosf(r[2]) * px3 - sinf(r[2]) * py3;
      float ay = sinf(r[2]) * px3 + cosf(r[2]) * py3;
      float az = pz3 - 150;

      p2x[i] = width / 2 + ax * size / az;
      p2y[i] = height / 2 + ay * size / az;
    }

    screen.clear();
    for (int i = 0; i < 3; i++) {
      screen.line(p2x[i], p2y[i], p2x[i + 1], p2y[i + 1], STEAMI_WHITE);
      screen.line(p2x[i + 4], p2y[i + 4], p2x[i + 5], p2y[i + 5], STEAMI_WHITE);
      screen.line(p2x[i], p2y[i], p2x[i + 4], p2y[i + 4], STEAMI_WHITE);
    }
    screen.line(p2x[3], p2y[3], p2x[0], p2y[0], STEAMI_WHITE);
    screen.line(p2x[7], p2y[7], p2x[4], p2y[4], STEAMI_WHITE);
    screen.line(p2x[3], p2y[3], p2x[7], p2y[7], STEAMI_WHITE);
    screen.show();
  }
}

// Les deux images du visage, 12 x 12 cases : le regard d'un côté, puis de l'autre.
static const uint8_t SMILE[2][12][12] = {
    {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1, 0},
     {1, 1, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1},
     {1, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 1},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1, 0},
     {1, 1, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1},
     {1, 1, 1, 0, 1, 0, 0, 1, 1, 1, 0, 1},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
};

static void displaySteami() {
  screen.clear();
  // Cases de 9 px sur l'écran de 128 px, la grille centrée sur l'écran.
  int cell = u(9);
  int offset = (screen.width() - 12 * cell) / 2;
  int s = 0;
  uint32_t lastFrame = 0;
  bool first = true;
  while (!menuPressed()) {
    if (first || millis() - lastFrame >= 1000) {  // une image par seconde
      first = false;
      lastFrame = millis();
      s = (s + 1) % 2;
      for (int y = 0; y < 12; y++) {
        for (int x = 0; x < 12; x++) {
          SteamiRgb color = SMILE[s][y][x] ? STEAMI_WHITE : STEAMI_BLACK;
          screen.rect(x * cell + offset, y * cell + offset, cell, cell, color, true);
        }
      }
      screen.show();
    }
    delay(10);
  }
}

static void showScreens(int index) {
  switch (index) {
    case 0: displayText(); break;
    case 1: displayGray(); break;
    case 2: displayAnim(); break;
    case 3: displaySteami(); break;
  }
}

void screenMenu() {
  Serial.println("--- ÉCRAN ---");
  int screenIndex = 0;
  for (;;) {
    displayMenu("ÉCRAN", SCREENS, SCREEN_COUNT, screenIndex);
    SteamiButton btn = waitForButton();
    if (btn == SteamiButton::A) {
      Serial.println("A");
      screenIndex--;
    } else if (btn == SteamiButton::B) {
      Serial.println("B");
      screenIndex++;
    } else if (btn == SteamiButton::MENU) {
      if (screenIndex == SCREEN_COUNT - 1) break;  // QUITTER
      showScreens(screenIndex);
    }
    screenIndex = wrapIndex(screenIndex, SCREEN_COUNT);
  }
}
