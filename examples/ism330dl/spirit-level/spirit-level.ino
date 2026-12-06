// Niveau à bulle sur l'écran, avec l'accéléromètre ISM330DL.
//
// Poser la carte à plat, écran vers le haut. La bulle se déplace vers le côté le plus haut, comme
// la bulle d'air d'un niveau, et l'angle avec l'horizontale s'écrit en dessous. Quand l'angle
// descend sous LEVEL_DEG, la bulle devient VERTE et le texte indique « A PLAT » ; elle redevient
// BLANCHE au-dessus de UNLEVEL_DEG (l'écart entre les deux évite que l'état clignote à la limite).
//
// Appuyer sur A pour mettre le niveau à zéro sur la surface où la carte est posée (décalages de
// l'ISM330DL, moyennés sur ZERO_SAMPLES mesures) ; appuyer sur B pour annuler ce zéro. Un appui
// bref pendant le dessin d'une image est vu à la lecture suivante du bouton.
//
// Le même croquis tourne sur toutes les révisions : l'écran de 128 px à 16 niveaux de gris sur
// une V1a ou une V1b, l'écran couleur de 240 px sur une V1c. Le dessin suit screen.width().
// L'accélération vient du pilote SteamiISM330DL, le dessin de SteamiScreen, les boutons de
// SteamiButtons.
//
// Axes : écran vers le haut, l'accéléromètre lit x > 0 quand le bord du haut descend et y > 0
// quand le bord droit descend (la convention de SteamiISM330DL::orientation()).
//
// screen.begin() vient en premier dans setup() : l'image de la V1c fait 115 200 octets d'un seul
// bloc, plus facile à obtenir tant que le tas est vide.
//
// Si l'ISM330DL ne répond pas, l'écran le dit et le croquis s'arrête.
// Reprend l'exemple DigitalLevel de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiButtons.h>
#include <SteamiISM330DL.h>
#include <SteamiScreen.h>

// --- Réglages -------------------------------------------------------------------------------

constexpr float LEVEL_DEG = 1.0F;        // sous cet angle, la carte est à plat
constexpr float UNLEVEL_DEG = 1.5F;      // au-dessus, elle n'est plus à plat
constexpr float FULL_SCALE_DEG = 15.0F;  // la bulle touche l'anneau à cet angle
constexpr float SMOOTHING = 0.3F;        // poids d'une nouvelle mesure, 1 pour ne pas lisser
constexpr uint8_t ZERO_SAMPLES = 20;     // mesures moyennées quand A met le niveau à zéro
constexpr uint32_t LOOP_MS = 50;         // pause entre deux images

// --------------------------------------------------------------------------------------------

SteamiScreen screen;
SteamiButtons buttons;
SteamiISM330DL imu(Steami.wire());  // le bus I2C interne de la carte

float ax = 0.0F;  // accélération lissée, en g
float ay = 0.0F;
float az = -1.0F;
bool level = false;

void stopWithError(const char* message) {
  Serial.println(message);
  screen.clear();
  screen.title("Niveau");
  screen.subtitle("ISM330DL", "absent", STEAMI_RED);
  screen.show();
  while (true) {
    delay(1000);
  }
}

// Moyenne quelques mesures sans décalage, puis les garde comme nouveaux décalages de x et y.
// z n'a pas de décalage : il porte la pesanteur.
void zeroLevel() {
  screen.clear();
  screen.title("Niveau");
  screen.subtitle("Mise a zero", "ne pas bouger");
  screen.show();

  imu.setAccelOffset(0.0F, 0.0F, 0.0F);
  float sumX = 0.0F;
  float sumY = 0.0F;
  uint8_t count = 0;
  for (uint8_t i = 0; i < ZERO_SAMPLES; i++) {
    SteamiISM330DL::Vector3 a{};
    if (imu.accelerationG(a)) {
      sumX += a.x;
      sumY += a.y;
      count++;
    }
    delay(20);  // une nouvelle mesure à 104 Hz
  }
  if (count > 0) {
    imu.setAccelOffset(sumX / count, sumY / count, 0.0F);
    ax = 0.0F;  // les valeurs lissées repartent du nouveau zéro
    ay = 0.0F;
  }

  Serial.print("Décalages du zéro (g) : x=");
  Serial.print(imu.accelOffset().x, 3);
  Serial.print(" y=");
  Serial.println(imu.accelOffset().y, 3);
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attendre jusqu'à 2 s un moniteur branché — sur le CDC USB de la STeaMi,
    // !Serial reste vrai tant que l'hôte n'a pas énuméré la carte.
  }

  screen.begin();  // en premier : voir la note sur l'image en tête de fichier
  buttons.begin();

  if (!imu.begin()) {
    stopWithError("ISM330DL absent.");
  }

  SteamiISM330DL::Vector3 a{};
  if (imu.accelerationG(a)) {
    ax = a.x;
    ay = a.y;
    az = a.z;
  }

  Serial.println("Incliner la carte. A : mettre le niveau à zéro, B : annuler le zéro.");
}

void draw(float tiltDeg) {
  const int16_t cx = screen.centerX();
  const int16_t cy = screen.centerY();
  const int16_t w = screen.width();
  // Dimensions en pixels de l'écran de 128 px, mises à l'échelle du panneau.
  const int16_t ringR = 34 * w / 128;
  const int16_t bubbleR = 8 * w / 128;
  const int16_t targetR = 10 * w / 128;
  const int16_t maxOffset = ringR - bubbleR - 2 * w / 128;

  // La bulle va du côté haut : à l'opposé de la pente (y, -x) sur l'écran.
  int16_t bx = cx;
  int16_t by = cy;
  const float h = sqrtf(ax * ax + ay * ay);
  if (h > 1e-4F) {
    const float ratio = tiltDeg >= FULL_SCALE_DEG ? 1.0F : tiltDeg / FULL_SCALE_DEG;
    const float d = ratio * maxOffset;
    bx = cx + static_cast<int16_t>(lroundf(-ay / h * d));
    by = cy + static_cast<int16_t>(lroundf(ax / h * d));
  }

  char text[24];
  if (level) {
    snprintf(text, sizeof(text), "A PLAT");
  } else {
    // Dixièmes de degré en entiers : l'angle va de 0 à 90 degrés.
    const int tenths = static_cast<int>(lroundf(tiltDeg * 10.0F));
    snprintf(text, sizeof(text), "%d.%d deg", tenths / 10, tenths % 10);
  }

  const SteamiRgb bubbleColor = level ? STEAMI_GREEN : STEAMI_WHITE;

  screen.clear();
  screen.title("Niveau");
  screen.circle(cx, cy, ringR, STEAMI_DARK);
  screen.hline(cx - ringR, cy, 2 * ringR + 1, STEAMI_GRID_DARK);
  screen.vline(cx, cy - ringR, 2 * ringR + 1, STEAMI_GRID_DARK);
  screen.circle(cx, cy, targetR, STEAMI_GRAY);
  screen.circle(bx, by, bubbleR, bubbleColor, true);
  screen.subtitle(text, level ? STEAMI_GREEN : STEAMI_LIGHT);
  screen.show();  // une image à la fois : pas de scintillement
}

void loop() {
  const uint32_t start = millis();

  if (buttons.wasPressed(SteamiButton::A)) {
    zeroLevel();
  } else if (buttons.wasPressed(SteamiButton::B)) {
    imu.setAccelOffset(0.0F, 0.0F, 0.0F);
    Serial.println("Zéro annulé.");
  }

  SteamiISM330DL::Vector3 a{};
  if (imu.accelerationG(a)) {
    ax += SMOOTHING * (a.x - ax);
    ay += SMOOTHING * (a.y - ay);
    az += SMOOTHING * (a.z - az);
  }

  // Angle entre la pesanteur et l'axe de l'écran, quelle que soit la face vers le haut.
  const float tiltDeg = atan2f(sqrtf(ax * ax + ay * ay), fabsf(az)) * 180.0F / PI;

  const bool wasLevel = level;
  level = level ? tiltDeg < UNLEVEL_DEG : tiltDeg < LEVEL_DEG;
  if (level != wasLevel) {
    Serial.println(level ? "A plat." : "Pas à plat.");
  }

  draw(tiltDeg);

  const uint32_t spent = millis() - start;
  if (spent < LOOP_MS) {
    delay(LOOP_MS - spent);
  }
}
