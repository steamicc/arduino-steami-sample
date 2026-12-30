// I-Novmicro i16 : station météo à plusieurs cartes, carte émettrice.
//
// Jumeau du programme MicroPython inovmicro/i16-station-emettrice de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i16-station-emettrice
//
// Une carte mesure la température, l'arrondit à l'unité et l'envoie par radio sous le nom « temp »,
// dans le groupe 1. Elle attend ensuite entre 4 et 6 secondes, au hasard : deux émettrices ne
// parlent ainsi pas toujours en même temps. L'écran montre la dernière mesure envoyée et le nom
// radio de la carte.
//
// Les deux autres émettrices ont le même croquis, avec un autre capteur et un autre nom :
// SteamiHumidity et « hum », SteamiPressure et « pres ». La carte collectrice a le croquis
// i16-station-collectrice.
//
// Matériel : deux à quatre cartes STeaMi équipées de la pile radio BLE HCI Layer : une collectrice
// et une à trois émettrices. Même croquis sur toutes les révisions.

#include <STeaMi.h>
#include <SteamiRadio.h>
#include <math.h>

const uint8_t GROUPE = 1;
const char NOM[] = "temp";
const uint32_t PAUSE_MIN_MS = 4000;
const uint32_t PAUSE_MAX_MS = 6000;

SteamiScreen ecran;
SteamiTemperature capteur;
SteamiRadio radio;
bool pret = false;
uint32_t dernierEnvoi = 0;
uint32_t pause = 0;

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image de l'écran demande beaucoup de mémoire
  capteur.begin();
  if (!radio.begin()) {
    Serial.print("Pas de radio : ");
    Serial.println(radio.error());
    return;
  }
  radio.setGroup(GROUPE);
  radio.showActivity(ecran);
  // Le nom radio change d'une carte à l'autre : chacune a sa propre suite de nombres au hasard.
  uint32_t graine = micros();
  for (const char* c = radio.name().c_str(); *c != '\0'; c++) {
    graine = graine * 31 + *c;
  }
  randomSeed(graine);
  pret = true;
}

void loop() {
  if (!pret) {
    return;
  }
  radio.update();
  if (millis() - dernierEnvoi < pause) {
    delay(10);
    return;
  }
  float lue = capteur.read();
  if (!isnan(lue)) {
    int mesure = lroundf(lue);
    ecran.clear();
    ecran.title("Émettrice");
    ecran.value(mesure, "", SteamiAt::CENTER, NOM);
    ecran.subtitle(radio.name().c_str());
    ecran.show();
    radio.sendValue(NOM, mesure);
    Serial.print("Envoi ");
    Serial.print(NOM);
    Serial.print(" = ");
    Serial.println(mesure);
  }
  dernierEnvoi = millis();
  pause = random(PAUSE_MIN_MS, PAUSE_MAX_MS + 1);
}
