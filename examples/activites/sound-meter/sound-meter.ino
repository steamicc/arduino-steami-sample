// Activité « Sonomètre », portée du programme MicroPython activites/sound-meter :
// https://github.com/steamicc/micropython-steami-sample/blob/v1.0.0/examples/activites/sound-meter/main.py
//
// Le microphone mesure le son sur des fenêtres de 200 ms. À chaque fenêtre
// finie, l'écran montre son niveau sur une jauge de 30 à 100 dB SPL, en
// vert, jaune puis rouge, avec le niveau le plus fort depuis le départ ; le
// moniteur série (115200 bauds) écrit les deux.
//
// read() donne une estimation en dB SPL, d'environ 30 (une pièce calme, le
// bruit du microphone) à 100 (la saturation numérique) au volume par défaut.
// Elle n'est pas pondérée A : un grondement grave paraît plus fort que sur un
// sonomètre en dB(A).

#include <SteamiScreen.h>
#include <SteamiMicrophone.h>
#include <math.h>

const uint16_t WINDOW_MS = 200;  // une mesure par fenêtre
const float GAUGE_MIN = 30;      // dB SPL : à peu près le bruit du microphone
const float GAUGE_MAX = 100;     // dB SPL : la saturation au volume par défaut
const float LOUD_DB = 60;        // couleur de la jauge : vert en dessous, jaune à partir d'ici
const float VERY_LOUD_DB = 80;   // rouge à partir d'ici

SteamiScreen ecran;
SteamiMicrophone micro;
float loudest = 0;  // le niveau le plus fort depuis le départ

SteamiRgb colorOf(float db) {
  if (db >= VERY_LOUD_DB) {
    return STEAMI_RED;
  }
  if (db >= LOUD_DB) {
    return STEAMI_YELLOW;
  }
  return STEAMI_GREEN;               // aussi pour NAN
}

void draw(float db) {
  ecran.clear();
  ecran.gauge(db, GAUGE_MIN, GAUGE_MAX, colorOf(db));  // la jauge d'abord, le texte par-dessus
  ecran.title("SOUND");
  ecran.value(db, "dB SPL");         // sans décimale (setDecimals(0)) ; NAN s'écrit --
  char ligne[16];
  snprintf(ligne, sizeof(ligne), "max %ld", lroundf(loudest));
  ecran.subtitle(ligne);
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  // L'écran d'abord : son image demande un grand bloc de mémoire.
  ecran.begin();
  ecran.setDecimals(0);

  if (!micro.begin()) {
    Serial.print("No microphone: ");
    Serial.println(micro.error());
    ecran.clear();
    ecran.title("SOUND METER");
    ecran.subtitle("No microphone", micro.error());
    ecran.show();
    while (true) {
      delay(1000);
    }
  }

  micro.setWindow(WINDOW_MS);
  Serial.print("Microphone: ");
  Serial.println(micro.chip());
}

void loop() {
  if (micro.levelReady()) {
    float db = micro.read();
    if (db > loudest) {              // faux pour NAN
      loudest = db;
    }
    Serial.print(db, 1);
    Serial.print(" dB SPL (max ");
    Serial.print(loudest, 1);
    Serial.println(")");
    draw(db);
  }
  delay(10);
}
