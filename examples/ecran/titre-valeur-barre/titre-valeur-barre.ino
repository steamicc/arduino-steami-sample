// Jumeau Arduino de l'exemple MicroPython ecran/titre-valeur-barre (version en blocs de la page « Écran » du wiki, docs/software/blocs/ecran.md).
// Affiche la distance mesurée : titre « Distance » en haut, valeur en mm au centre, barre pleine à 500 mm.

#include <SteamiDistance.h>
#include <SteamiScreen.h>

SteamiScreen ecran;  // en premier : l'image prend beaucoup de mémoire
SteamiDistance distance;

void setup() {
  ecran.begin();
  distance.begin();
}

void loop() {
  int d = distance.read();
  ecran.clear();
  ecran.title("Distance");
  ecran.value(d, "mm");
  ecran.bar(d, 500);
  ecran.show();
  delay(200);
}
