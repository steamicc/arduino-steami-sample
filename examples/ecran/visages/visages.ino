// Croquis de la page du wiki « Écran (docs/software/arduino/ecran.md) ».

// Croquis de la page du wiki « Écran (docs/software/arduino/ecran.md) ».

#include <SteamiButtons.h>
#include <SteamiScreen.h>

SteamiScreen ecran;
SteamiButtons boutons;

// Un dessin personnel : 8 octets, un par ligne de haut en bas, le bit 0x80 à gauche
const uint8_t SOURIRE[8] = {0x00, 0x24, 0x24, 0x00, 0x00, 0x42, 0x3C, 0x00};

const SteamiFace VISAGES[] = {SteamiFace::HAPPY,    SteamiFace::SAD,   SteamiFace::SURPRISED,
                              SteamiFace::SLEEPING, SteamiFace::ANGRY, SteamiFace::LOVE};
const char* const NOMS[] = {"HAPPY", "SAD", "SURPRISED", "SLEEPING", "ANGRY", "LOVE", "SOURIRE"};
const int NOMBRE = 7;  // les six visages intégrés, puis le dessin personnel

int choix = 0;

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  Serial.println("Bouton A : visage suivant, bouton B : visage précédent");
}

void loop() {
  int avant = choix;
  if (boutons.wasPressed(SteamiButton::A)) {
    choix = (choix + 1) % NOMBRE;
  }
  if (boutons.wasPressed(SteamiButton::B)) {
    choix = (choix + NOMBRE - 1) % NOMBRE;
  }
  if (choix != avant) {
    Serial.println(NOMS[choix]);
  }

  ecran.clear();
  if (choix == 5) {
    ecran.face(VISAGES[choix], STEAMI_RED);  // un cœur rouge : la couleur est le second argument
  } else if (choix < 5) {
    ecran.face(VISAGES[choix]);          // un des six visages intégrés
  } else {
    ecran.face(SOURIRE);                 // le dessin personnel
  }
  ecran.show();
  delay(50);
}
