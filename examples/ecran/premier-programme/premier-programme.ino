// Croquis de la page du wiki « Écran (docs/software/arduino/explorer/ecran/index.md) ».

// Affiche un titre, une température fixe et un sous-titre sur l'écran rond.

#include <SteamiScreen.h>

SteamiScreen ecran;

void setup() {
  Serial.begin(115200);
  if (!ecran.begin()) {                          // en premier : l'image prend beaucoup de mémoire
    Serial.print("Pas d'écran : ");
    Serial.println(ecran.error());
    return;
  }

  ecran.clear();
  ecran.title("STeaMi");
  ecran.value(21.5f, "°C", SteamiAt::CENTER, "TEMP");
  ecran.subtitle("Bonjour !");
  ecran.show();                                  // envoie l'image à l'écran
}

void loop() {}
