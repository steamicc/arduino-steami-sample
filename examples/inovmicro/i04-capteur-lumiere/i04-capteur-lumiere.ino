// Fiche I-Novmicro : mesurer la lumière ambiante.
//
// D'après la fiche Mesurer la lumière ambiante du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM, CC BY-SA 4.0.
// Jumeau du programme MicroPython i04-capteur-lumiere de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i04-capteur-lumiere
//
// Mesure la luminosité sur la broche P3 grâce à un pont diviseur (photorésistance et résistance de
// 10 kΩ) : plus il y a de lumière, plus la valeur lue (de 0 à 65535) est grande. La valeur s'écrit
// sur la console série (115200 bauds) à chaque tour (toutes les 500 ms). La LED RVB de la carte
// s'allume en vert si la valeur dépasse SEUIL_CLAIR, en rouge sinon ; ce seuil est à régler selon
// l'éclairage de la pièce. Sans le montage branché, la valeur flotte sans provoquer d'erreur.
//
// Matériel : la LED RVB de la carte, un adaptateur pour le connecteur edge, une photorésistance
// entre 3V3 et P3 et une résistance de 10 kΩ entre P3 et GND. Ne jamais dépasser 3,3 V sur P3.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

// Seuil de luminosité (0 à 65535), à régler selon l'éclairage de la pièce.
constexpr int SEUIL_CLAIR = 30000;
constexpr unsigned long PAUSE_MS = 500;
constexpr auto BROCHE_CAPTEUR = P3;

SteamiLed leds;

void setup() {
  Serial.begin(115200);
  analogReadResolution(16);
}

void loop() {
  int lumiere = analogRead(BROCHE_CAPTEUR);
  Serial.println(lumiere);

  if (lumiere > SEUIL_CLAIR) {
    leds.off();
    leds.on(SteamiLed::GREEN);
  } else {
    leds.off();
    leds.on(SteamiLed::RED);
  }

  delay(PAUSE_MS);
}
