// Croquis de la page du wiki « Avec le pilote IMP34DT05 (docs/software/arduino/explorer/son/microphone/pilote.md) ».

#include <SteamiScreen.h>
#include <SteamiIMP34DT05.h>

SteamiScreen ecran;
SteamiIMP34DT05 micro;               // pas de Steami.wire() : le micro n'est pas sur le bus I2C

void setup() {
  Serial.begin(115200);
  ecran.begin();                     // l'écran d'abord : il lui faut beaucoup de mémoire
  if (!micro.begin()) {
    Serial.println("IMP34DT05 non détecté");
    while (true) {}
  }
  micro.setLevelWindowMs(200);       // un niveau toutes les 200 ms, stable comme un sonomètre
}

void loop() {
  if (!micro.levelReady()) {
    return;                          // la fenêtre de 200 ms n'est pas finie
  }
  float db = micro.levelDbSpl();     // dB SPL estimé, sans l'étalonnage enregistré dans la carte
  Serial.print("Niveau : ");
  Serial.print(db, 1);
  Serial.println(" dB SPL");
  ecran.clear();
  ecran.gauge(db, 30, 100);          // la jauge d'abord (30 à 100 dB SPL), le texte par-dessus
  ecran.title("Son");
  ecran.value(db, "dB SPL");         // NAN s'écrit --
  ecran.show();
}
