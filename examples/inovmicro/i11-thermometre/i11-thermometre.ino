// Fiche I-Novmicro : afficher un thermomètre très lisible.
//
// D'après la fiche Afficher un thermomètre très lisible du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM, CC BY-SA 4.0.
// Jumeau du programme MicroPython i11-thermometre de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i11-thermometre
//
// Mesure la température toutes les 500 ms et l'affiche à l'écran sous forme d'une jauge (dessinée en
// premier), de la valeur en degrés Celsius au centre et d'un message de confort en bas. Sur la
// révision V1c, la carte chauffe et indique environ 4,7 °C de plus que l'air ambiant.
//
// Matériel : le capteur de température et l'écran de la carte, sur toutes les révisions. Aucun
// montage.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

constexpr float TEMP_MIN = 0.0f;
constexpr float TEMP_MAX = 50.0f;
constexpr float SEUIL_FROID = 16.0f;
constexpr float SEUIL_FRAIS = 20.0f;
constexpr float SEUIL_CONFORT = 26.0f;
constexpr float SEUIL_CHAUD = 30.0f;
constexpr unsigned long PAUSE_MS = 500;

SteamiScreen ecran;
SteamiTemperature capteur;

const char* confort(float temperature) {
  if (temperature < SEUIL_FROID) {
    return "Trop froid !";
  }
  if (temperature < SEUIL_FRAIS) {
    return "Un peu frais";
  }
  if (temperature <= SEUIL_CONFORT) {
    return "Confortable";
  }
  if (temperature <= SEUIL_CHAUD) {
    return "Un peu chaud";
  }
  return "Trop chaud !";
}

void setup() {
  ecran.begin();
  capteur.begin();
}

void loop() {
  float temperature = capteur.read();

  ecran.clear();
  // La jauge est dessinée avant la valeur pour rester à l'arrière-plan.
  ecran.gauge(temperature, TEMP_MIN, TEMP_MAX);
  ecran.value(temperature, "°C", SteamiAt::CENTER, "Température");
  ecran.subtitle(confort(temperature));
  ecran.show();

  delay(PAUSE_MS);
}
