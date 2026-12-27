// Croquis de la page du wiki « Le niveau sonore (docs/software/arduino/explorer/son/microphone/niveau.md) ».

#include <SteamiScreen.h>
#include <SteamiMicrophone.h>

SteamiScreen ecran;
SteamiMicrophone micro;

void setup() {
  Serial.begin(115200);
  ecran.begin();                     // l'écran d'abord : il lui faut beaucoup de mémoire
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
  ecran.gauge(db, 30, 100);          // la jauge d'abord (30 à 100 dB SPL), le texte par-dessus
  ecran.title("Son");
  ecran.value(db, "dB SPL");         // NAN s'écrit --
  ecran.show();
}
