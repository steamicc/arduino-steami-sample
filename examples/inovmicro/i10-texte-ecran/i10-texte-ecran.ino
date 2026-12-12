// Fiche I-Novmicro : afficher du texte sur l'écran.
//
// D'après la fiche Afficher du texte sur l'écran du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM, CC BY-SA 4.0.
// Jumeau du programme MicroPython i10-texte-ecran de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i10-texte-ecran
//
// Compose une seule image en mémoire — un titre, un cœur en texte au centre et un trait en bas —
// puis l'envoie à l'écran avec show(). Sans boucle : le dessin n'apparaît qu'à show().
//
// Matériel : l'écran de la carte, sur toutes les révisions. Aucun montage.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

SteamiScreen ecran;

void setup() {
  ecran.begin();

  // Tout est dessiné en mémoire tampon : rien n'apparaît à l'écran avant show().
  ecran.clear();
  ecran.title("Hello World");
  ecran.text("<3", SteamiAt::CENTER);
  ecran.text("------------", SteamiAt::S);
  ecran.show();
}

void loop() {
}
