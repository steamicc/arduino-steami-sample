// Écran : une station climat avec un indice de confort.
//
// Affiche en direct la température, l'humidité et la pression avec un indice de confort, avec la
// classe SteamiScreen. Une jauge en anneau, ouverte en bas, suit le bord de l'écran, de 0 à 50 :
// elle se remplit en proportion de la température, dans une couleur qui dépend du confort. Au
// centre, la température ; en bas, l'humidité et la pression, puis le verdict. L'image est refaite
// chaque seconde. Le moniteur série (115200 bauds) écrit au démarrage, puis chaque seconde les
// trois mesures :
//   Station climat démarrée
//   T:23.4C  H:45.2%  P:1008hPa
//
// Le verdict et la couleur de la jauge suivent ces règles, dans cet ordre :
//   IDEAL    vert        température de 18 à 26 °C, humidité de 40 à 60 %, pression de 1000 à 1025 hPa
//   CHAUD    rouge       sinon, température au-dessus de 30 °C ou humidité au-dessus de 75 %
//   FROID    gris        sinon, température sous 15 °C ou humidité sous 25 %
//   P BASSE  gris        sinon, pression sous 1000 hPa
//   P HAUTE  gris clair  sinon, pression au-dessus de 1025 hPa
//   OK       blanc       dans les autres cas
// Si un capteur ne répond pas, sa mesure vaut NAN : l'écran affiche « -- » et « pas de mesure »,
// et le moniteur série n'écrit plus de mesures.
//
// Le même croquis tourne sur la V1a, la V1b et la V1c : les classes STeaMi choisissent les
// capteurs et l'écran.
//   - V1a et V1b : WSEN-HIDS (température, humidité), WSEN-PADS (pression), écran de 128 px à 16
//     niveaux de gris ;
//   - V1c : BME280 (température, humidité, pression), écran couleur de 240 px.
//
// screen.begin() vient en premier dans setup() : l'image de la V1c fait 115 200 octets d'un seul
// bloc, plus facile à obtenir tant que le tas est vide.
// Jumeau du programme MicroPython steami-screen/station-env de micropython-steami-sample.

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiHumidity.h>
#include <SteamiPressure.h>
#include <SteamiScreen.h>
#include <SteamiTemperature.h>

SteamiScreen screen;
SteamiTemperature temperature;
SteamiHumidity humidity;
SteamiPressure pressure;

// --- Seuils de confort ---
const float TEMP_MIN = 18.0, TEMP_MAX = 26.0;
const float HUM_MIN = 40.0, HUM_MAX = 60.0;
const float PRES_MIN = 1000.0, PRES_MAX = 1025.0;

const unsigned long PAUSE_MS = 1000;

// Choisit le texte et la couleur qui décrivent le confort dans la pièce.
const char* verdictConfort(float temp, float hum, float pres, SteamiRgb& couleur) {
  if (temp >= TEMP_MIN && temp <= TEMP_MAX && hum >= HUM_MIN && hum <= HUM_MAX &&
      pres >= PRES_MIN && pres <= PRES_MAX) {
    couleur = STEAMI_GREEN;
    return "IDEAL";
  }
  if (temp > 30 || hum > 75) {
    couleur = STEAMI_RED;
    return "CHAUD";
  }
  if (temp < 15 || hum < 25) {
    couleur = STEAMI_GRAY;
    return "FROID";
  }
  if (pres < PRES_MIN) {
    couleur = STEAMI_GRAY;
    return "P BASSE";
  }
  if (pres > PRES_MAX) {
    couleur = STEAMI_LIGHT;
    return "P HAUTE";
  }
  couleur = STEAMI_WHITE;
  return "OK";
}

// Dessine une image avec toutes les mesures et l'indice de confort.
void dessiner(float temp, float hum, float pres) {
  SteamiRgb couleur = STEAMI_WHITE;
  const char* texte = verdictConfort(temp, hum, pres, couleur);
  char ligne[24];
  snprintf(ligne, sizeof(ligne), "H:%d%%  P:%dhPa", (int)lroundf(hum), (int)lroundf(pres));

  screen.clear();
  screen.gauge((int)temp, 0, 50, couleur);
  screen.title("CLIMAT");
  screen.value(temp, "C");
  screen.subtitle(ligne, texte);
  screen.show();
}

// Dessine une image quand un capteur ne donne pas de mesure.
void dessinerAbsence() {
  screen.clear();
  screen.title("CLIMAT");
  screen.value("--", "C");
  screen.subtitle("pas de mesure");
  screen.show();
}

void setup() {
  Serial.begin(115200);  // l'écran et les capteurs y écrivent leurs erreurs
  screen.begin();        // réserve l'image en mémoire, au début du croquis
  temperature.begin();
  humidity.begin();
  pressure.begin();
  Serial.println("Station climat démarrée");
}

void loop() {
  float temp = temperature.read();
  float hum = humidity.read();
  float pres = pressure.read();
  if (isnan(temp) || isnan(hum) || isnan(pres)) {
    // Un capteur n'a pas répondu : la bibliothèque a écrit pourquoi sur le moniteur série.
    dessinerAbsence();
  } else {
    hum = constrain(hum, 0.0f, 100.0f);
    Serial.print("T:");
    Serial.print(temp, 1);
    Serial.print("C  H:");
    Serial.print(hum, 1);
    Serial.print("%  P:");
    Serial.print(pres, 0);
    Serial.println("hPa");
    dessiner(temp, hum, pres);
  }
  delay(PAUSE_MS);
}
