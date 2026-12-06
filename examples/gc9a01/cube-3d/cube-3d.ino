// Un cube 3D qui tourne : un cube en fil de fer tourne sans fin au centre de l'écran, en
// perspective, sur deux axes.
//
// Le croquis détecte l'écran de la carte et garde, pour chaque écran, son propre dessin :
// - V1c, écran rond couleur de 240 px (GC9A01) : arêtes de trois couleurs, rouge pour la face
//   arrière, cyan pour la face avant, jaune pour les quatre arêtes qui les relient ;
// - V1a et V1b, écran de 128 px à 16 niveaux de gris (SSD1327) : arêtes blanches, cube plus
//   petit et rotation plus lente, avec une pause de 30 ms entre deux images.
//
// L'écran est un SteamiScreen : sa largeur (240 ou 128 px) dit de quelle révision il s'agit.
// screen.begin() vient en premier dans setup() : l'image de la V1c fait 115 200 octets d'un seul
// bloc, plus facile à obtenir tant que le tas est vide.
// Reprend les exemples rotating_3d_cube de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiScreen.h>

SteamiScreen screen;

struct Point3D {
  float x;
  float y;
  float z;
};

const Point3D cube[8] = {
  {-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1},
  {-1, -1, 1},  {1, -1, 1},  {1, 1, 1},  {-1, 1, 1},
};

const uint8_t edges[12][2] = {
  {0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7},
};

// Face arrière, face avant, puis les quatre arêtes qui les relient (écran couleur seulement).
constexpr SteamiRgb CYAN(0, 255, 255);
const SteamiRgb edgeColors[3] = {STEAMI_RED, CYAN, STEAMI_YELLOW};

int16_t screenX[8];
int16_t screenY[8];
float angle = 0.0f;

// Réglages de chaque écran : centre et échelle de la perspective, pas de rotation, pause.
bool roundScreen = false;
int16_t center = 64;
float scale = 42.0f;
float angleStep = 0.06f;
uint32_t pauseMs = 30;

void setup() {
  Serial.begin(115200);
  delay(2000);

  if (!screen.begin()) {
    Serial.print("Pas d'écran : ");
    Serial.println(screen.error());
    while (true) {
      delay(1000);
    }
  }

  // Sur une V1c, l'écran fait 240 px ; sur une V1a ou une V1b, 128 px.
  roundScreen = screen.width() == 240;
  if (roundScreen) {
    center = 120;
    scale = 110.0f;
    angleStep = 0.08f;
    pauseMs = 0;
  }
}

void loop() {
  screen.clear(STEAMI_BLACK);

  float sinA = sin(angle);
  float cosA = cos(angle);
  float sinB = sin(angle * 0.7f);
  float cosB = cos(angle * 0.7f);

  for (uint8_t i = 0; i < 8; i++) {
    float x = cube[i].x;
    float y = cube[i].y;
    float z = cube[i].z;

    float x1 = x * cosA - z * sinA;
    float z1 = x * sinA + z * cosA;
    float y1 = y * cosB - z1 * sinB;
    float z2 = y * sinB + z1 * cosB + 4.0f;

    screenX[i] = center + (int16_t)(x1 * scale / z2);
    screenY[i] = center + (int16_t)(y1 * scale / z2);
  }

  for (uint8_t i = 0; i < 12; i++) {
    uint8_t a = edges[i][0];
    uint8_t b = edges[i][1];
    screen.line(screenX[a], screenY[a], screenX[b], screenY[b],
                roundScreen ? edgeColors[i / 4] : STEAMI_WHITE);
  }

  screen.show();
  angle += angleStep;
  if (pauseMs > 0) {
    delay(pauseMs);
  }
}
