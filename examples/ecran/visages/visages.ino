// Croquis de la page du wiki « Visages (docs/software/arduino/explorer/ecran/widgets/visages.md) ».

#include <SteamiButtons.h>
#include <SteamiScreen.h>

SteamiScreen ecran;
SteamiButtons boutons;

// Un dessin personnel : 8 octets, un par ligne de haut en bas, le bit 0x80 à gauche
const uint8_t SOURIRE[8] = {0x00, 0x24, 0x24, 0x00, 0x00, 0x42, 0x3C, 0x00};

// Les treize visages et les trois signes intégrés, puis le nom du dessin personnel
const SteamiFace VISAGES[] = {
    SteamiFace::HAPPY, SteamiFace::SAD,   SteamiFace::SURPRISED, SteamiFace::SLEEPING,
    SteamiFace::ANGRY, SteamiFace::LOVE,  SteamiFace::NEUTRAL,   SteamiFace::WINK,
    SteamiFace::JOY,   SteamiFace::SILLY, SteamiFace::CONFUSED,  SteamiFace::COOL,
    SteamiFace::SKULL, SteamiFace::YES,   SteamiFace::NO,        SteamiFace::HEART};
const char* const NOMS[] = {"HAPPY",   "SAD",  "SURPRISED", "SLEEPING", "ANGRY",    "LOVE",
                            "NEUTRAL", "WINK", "JOY",       "SILLY",    "CONFUSED", "COOL",
                            "SKULL",   "YES",  "NO",        "HEART",    "SOURIRE"};
const int NOMBRE = 17;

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
  if (choix == 16) {
    ecran.face(SOURIRE);  // le dessin personnel
  } else if (VISAGES[choix] == SteamiFace::HEART) {
    ecran.face(VISAGES[choix], STEAMI_RED);  // un cœur rouge : la couleur est le second argument
  } else {
    ecran.face(VISAGES[choix]);  // un visage ou un signe intégré
  }
  ecran.show();
  delay(50);
}
