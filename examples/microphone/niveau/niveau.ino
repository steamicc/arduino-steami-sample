// Jumeau Arduino de l'exemple MicroPython microphone/niveau (version en blocs de la page « Microphone » du wiki, docs/software/blocs/capteurs/microphone.md).
// Affiche le niveau sonore en dB sous le titre « Son » et l'écrit sur la console série, deux fois par seconde.

#include <SteamiMicrophone.h>
#include <SteamiScreen.h>

SteamiScreen ecran;
SteamiMicrophone microphone;

void setup() {
  Serial.begin(115200);
  ecran.begin();
  microphone.begin();
}

void loop() {
  float db = microphone.read();
  ecran.clear();
  ecran.title("Son");
  // Niveau arrondi à l'unité ; « -- » quand le microphone ne répond pas.
  ecran.value(isnan(db) ? SteamiValue(db) : SteamiValue((int)lroundf(db)), "dB");
  ecran.show();
  Serial.println(db);
  delay(500);
}
