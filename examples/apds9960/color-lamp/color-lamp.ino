// Lampe de couleur : affiche sur l'écran la couleur dominante d'un objet tenu près de l'APDS9960.
//
// Le croquis calibre d'abord la lumière ambiante (laisser le capteur découvert), puis affiche la
// couleur dominante (ROUGE, VERT, BLEU, MIXTE ou SOMBRE) et les valeurs brutes R, G, B et C dans
// une grille de 2 x 2. Le fond est un gris qui suit la lumière ambiante, avec un texte noir sur
// fond clair et blanc sur fond sombre.
//
// L'écran est un SteamiScreen : le dessin fonctionne sur l'OLED SSD1327 (V1a/V1b) et sur le TFT
// rond GC9A01 (V1c). L'APDS-9960 lui-même n'est présent que sur V1a/V1b. La mise en page est
// donnée en unités de 128 px et mise à l'échelle de la largeur de l'écran par scaled().
//
// screen.begin() vient en premier dans setup() : le tampon d'image de la V1c fait 115 200 octets
// d'un seul bloc, plus facile à obtenir tant que le tas est vide.
//
// Ouvrir le moniteur série à 115200 bauds.
// Reprend l'exemple ColorLamp de la bibliothèque STeaMi (arduino-steami-lib).

#include <STeaMi.h>
#include <SteamiAPDS9960.h>
#include <SteamiBoard.h>
#include <SteamiScreen.h>

SteamiScreen screen;
SteamiAPDS9960 sensor(Steami.wire());  // le bus I2C interne de la carte

// Constantes de mise en page (lignes et colonnes en unités de 128 px)
static const uint16_t MIN_CLEAR = 10;
static const uint16_t DOMINANCE_THRESHOLD = 3;  // évite le scintillement des couleurs
static const int16_t TITLE_Y = 24;
static const int16_t COLOR_Y = 40;
static const int16_t GRID_ROW1_Y = 70;
static const int16_t GRID_ROW2_Y = 90;
static const int16_t GRID_COL1_X = 20;
static const int16_t GRID_COL2_X = 72;

// Constantes de calibration
static const int16_t CALIB_TEXT1_Y = 54;
static const int16_t CALIB_TEXT2_Y = 74;
static const uint16_t CALIB_SAMPLES = 30;
static const uint32_t CALIB_DELAY_MS = 100;
static const uint32_t CALIB_BUFFER_DIVISOR = 10;

static const uint32_t REFRESH_PERIOD_MS = 100;  // assez lent pour lire le texte

uint32_t maxClearLimit = 1;

// Une longueur en unités de 128 px, en pixels de cet écran (tronquée vers zéro).
int16_t scaled(int16_t v128) {
  return static_cast<int16_t>(static_cast<int32_t>(v128) * screen.width() / 128);
}

// Texte dont le coin en haut à gauche est en (x, y), en unités de 128 px.
void textAt(const char* s, int16_t x, int16_t y, SteamiRgb c) {
  screen.text(s, scaled(x), scaled(y), c);
}

// Texte centré horizontalement, son haut sur la ligne y (unités de 128 px).
void textCentered(const char* s, int16_t y, SteamiRgb c) {
  int16_t x = screen.width() / 2 - screen.textWidth(s) / 2;
  screen.text(s, x, scaled(y), c);
}

const char* dominantName(uint16_t c, uint16_t r, uint16_t g, uint16_t b) {
  if (c <= MIN_CLEAR) return "SOMBRE";
  if (r > g + DOMINANCE_THRESHOLD && r > b + DOMINANCE_THRESHOLD) return "ROUGE";
  if (g > r + DOMINANCE_THRESHOLD && g > b + DOMINANCE_THRESHOLD) return "VERT";
  if (b > r + DOMINANCE_THRESHOLD && b > g + DOMINANCE_THRESHOLD) return "BLEU";
  return "MIXTE";
}

void calibrate() {
  Serial.println("Calibration de la lumière ambiante... Laisser le capteur découvert.");
  screen.clear();
  textCentered("Calibration...", CALIB_TEXT1_Y, STEAMI_WHITE);
  textCentered("Ne pas couvrir", CALIB_TEXT2_Y, STEAMI_WHITE);
  screen.show();

  // Une moyenne de plusieurs mesures résiste mieux au bruit
  uint32_t total = 0;
  uint16_t count = 0;
  for (uint16_t i = 0; i < CALIB_SAMPLES; i++) {
    uint16_t clear = 0;
    if (sensor.ambientLight(clear)) {
      total += clear;
      count++;
    }
    delay(CALIB_DELAY_MS);
  }

  uint32_t average = count > 0 ? total / count : 0;

  // Une petite marge au-dessus de la moyenne, pour que le fond ne sature pas trop vite
  maxClearLimit = average + average / CALIB_BUFFER_DIVISOR;
  if (maxClearLimit == 0) maxClearLimit = 1;  // évite la division par zéro en lumière très faible

  Serial.print("Calibration terminée. Limite fixée à : ");
  Serial.println(maxClearLimit);
  delay(500);
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000);

  screen.begin();

  if (!sensor.begin()) {
    Serial.println("APDS9960 non détecté.");
    screen.clear();
    textCentered("APDS9960", CALIB_TEXT1_Y, STEAMI_WHITE);
    textCentered("non détecté", CALIB_TEXT2_Y, STEAMI_WHITE);
    screen.show();
    while (true) delay(1000);
  }

  sensor.enableLightSensor(false);

  Serial.println("=======================");
  Serial.println("    Lampe de couleur   ");
  Serial.println("=======================");

  calibrate();
}

void loop() {
  uint16_t c = 0;
  uint16_t r = 0;
  uint16_t g = 0;
  uint16_t b = 0;

  bool ok =
      sensor.ambientLight(c) && sensor.redLight(r) && sensor.greenLight(g) && sensor.blueLight(b);

  if (!ok) {
    Serial.println("Lecture de la lumière impossible.");
    delay(REFRESH_PERIOD_MS);
    return;
  }

  // Niveau de gris du fond (0 à 15), d'après le canal clair
  uint32_t clamped = c < maxClearLimit ? c : maxClearLimit;
  if (clamped < MIN_CLEAR) clamped = MIN_CLEAR;
  uint32_t level = clamped * 15 / maxClearLimit;
  uint8_t bgLevel = static_cast<uint8_t>(level > 15 ? 15 : level);

  // Texte sombre sur fond clair, et inversement
  SteamiRgb textColor = bgLevel > 7 ? STEAMI_BLACK : STEAMI_WHITE;

  screen.clear(SteamiRgb::gray(bgLevel));

  textCentered("Dominante :", TITLE_Y, textColor);
  textCentered(dominantName(c, r, g, b), COLOR_Y, textColor);

  // Valeurs RGBC brutes dans une grille de 2 x 2
  char line[12];
  snprintf(line, sizeof(line), "R:%u", static_cast<unsigned>(r));
  textAt(line, GRID_COL1_X, GRID_ROW1_Y, textColor);
  snprintf(line, sizeof(line), "G:%u", static_cast<unsigned>(g));
  textAt(line, GRID_COL2_X, GRID_ROW1_Y, textColor);
  snprintf(line, sizeof(line), "B:%u", static_cast<unsigned>(b));
  textAt(line, GRID_COL1_X, GRID_ROW2_Y, textColor);
  snprintf(line, sizeof(line), "C:%u", static_cast<unsigned>(c));
  textAt(line, GRID_COL2_X, GRID_ROW2_Y, textColor);

  screen.show();
  delay(REFRESH_PERIOD_MS);
}
