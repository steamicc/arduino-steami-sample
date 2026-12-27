// Croquis de la page du wiki « Le texte (docs/software/arduino/explorer/ecran/dessiner/texte.md) ».

// Écrit trois lignes centrées (deux à l'échelle 1, une à l'échelle 2),
// puis un texte au nord et un au sud de l'écran.

#include <SteamiScreen.h>

SteamiScreen ecran;

struct Ligne {
  const char* texte;
  uint8_t echelle;
};

const Ligne LIGNES[] = {{"Lundi", 1}, {"Été", 1}, {"23°C", 2}};

void setup() {
  Serial.begin(115200);
  if (!ecran.begin()) {                          // en premier : l'image prend beaucoup de mémoire
    Serial.print("Pas d'écran : ");
    Serial.println(ecran.error());
    return;
  }
  const int16_t cx = ecran.centerX();
  const int16_t cy = ecran.centerY();
  const int16_t h1 = ecran.textHeight();         // 8 sur une V1a ou une V1b, 16 sur une V1c
  const int16_t h2 = ecran.textHeight(2);        // la hauteur d'une ligne à l'échelle 2
  int16_t y = cy - (2 * h1 + h2) / 2;            // haut du bloc de trois lignes

  ecran.clear();
  for (const Ligne& ligne : LIGNES) {
    const int16_t largeur = ecran.textWidth(ligne.texte, ligne.echelle);
    ecran.text(ligne.texte, cx - largeur / 2, y, STEAMI_WHITE, ligne.echelle);
    y += ecran.textHeight(ligne.echelle);
  }
  ecran.text("Nord", SteamiAt::N, STEAMI_YELLOW);   // positions cardinales
  ecran.text("Sud", SteamiAt::S, STEAMI_GRAY);
  ecran.show();

  Serial.print("Caractères par ligne : ");
  Serial.println(ecran.maxChars());
}

void loop() {}
