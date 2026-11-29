// Croquis de la page du wiki « Capteurs (docs/software/arduino/capteurs.md) ».

#include <SteamiScreen.h>
#include <SteamiMicrophone.h>

SteamiScreen ecran;
SteamiMicrophone micro;

void setup() {
  Serial.begin(115200);
  ecran.begin();                     // l'écran avant le micro
  micro.setWindow(200);              // un niveau toutes les 200 ms, stable comme un sonomètre
  if (!micro.begin()) {
    Serial.println("Microphone non détecté");
    while (true) {}
  }
}

void loop() {
  if (!micro.levelReady()) {
    return;                          // la fenêtre de 200 ms n'est pas finie
  }
  float db = micro.read();           // dB SPL estimé, étalonnage enregistré compris
  Serial.print("Niveau : ");
  Serial.print(db, 1);
  Serial.println(" dB SPL");
  ecran.clear();
  ecran.gauge(db, 30, 100);          // d'abord la jauge, de 30 à 100 dB SPL
  ecran.title("Son");
  ecran.value(db, "dB SPL");         // NAN s'écrit --
  ecran.show();
}
