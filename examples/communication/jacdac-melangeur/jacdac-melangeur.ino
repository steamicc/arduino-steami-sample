// Mélangeur de couleurs Jacdac : fabriquer une couleur avec ses trois
// composantes, comme un écran ou une LED. Un curseur dose le rouge, l'autre le
// vert, et le bouton rotatif le bleu (20 crans de 0 à 255). L'anneau de LED
// montre la couleur obtenue, et l'écran les trois doses, en barres et en
// nombres de 0 à 255. Essayer rouge + vert, vert + bleu, les trois à fond…
//
// Au démarrage, le croquis demande de bouger le curseur du rouge, puis celui du
// vert : choose() attache chaque objet au curseur que l'on a touché. Dès que le
// curseur du rouge est choisi, l'anneau montre sa dose. Le bleu part de 0,
// quelle que soit la position du bouton rotatif : le tourner vers la droite
// pour en ajouter.
//
// Matériel : deux modules Slider, un module Rotary Button et le module RGB Ring
// de KittenBot, branchés sur le connecteur Jacdac de la carte.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacRgbRing anneau;
JacdacSlider curseurRouge;
JacdacSlider curseurVert;
JacdacRotaryButton molette;

const int ROUGE = 0;
const int VERT = 1;
const int BLEU = 2;
const SteamiRgb COULEURS[3] = {STEAMI_RED, STEAMI_GREEN, STEAMI_BLUE};
const int CRANS_MAX = 20;  // crans du bouton rotatif pour le bleu à fond

int doses[3] = {0, 0, 0};              // de 0 à 255
int dosesAffichees[3] = {-1, -1, -1};  // rien encore à l'écran
float cransBleu = 0;                   // de 0 à CRANS_MAX
float precedent = NAN;                 // la dernière position du bouton rotatif

void consigne(const char* quoi) {
  ecran.clear();
  ecran.title("MÉLANGEUR");
  ecran.subtitle("Bouger le curseur", quoi, STEAMI_WHITE);
  ecran.show();
}

// Les trois doses, en barres et en nombres
void afficher() {
  int largeur = ecran.width() / 2;  // longueur d'une barre pleine (255)
  int hauteur = ecran.height() / 12;
  int x = (ecran.width() - largeur) / 2;
  ecran.clear();
  ecran.title("MÉLANGEUR");
  for (int i = 0; i < 3; i++) {
    int y = ecran.height() / 3 + i * 2 * hauteur;
    ecran.rect(x, y, largeur, hauteur, COULEURS[i]);
    ecran.rect(x, y, largeur * doses[i] / 255, hauteur, COULEURS[i], true);
    char texte[12];
    snprintf(texte, sizeof(texte), "%d", doses[i]);
    ecran.text(texte, x + largeur + 6, y, STEAMI_WHITE);
  }
  ecran.subtitle("Couleur sur l'anneau", STEAMI_WHITE);
  ecran.show();
}

// La dose du curseur, de 0 à 255 ; celle d'avant s'il est débranché
int dose(JacdacSlider& curseur, int avant) {
  float position = curseur.position();
  if (isnan(position)) {
    return avant;
  }
  return (int)(position * 255 / 100);
}

// Lit la dose de bleu : on compte les crans tournés depuis la dernière lecture.
void lireBleu() {
  float crans = molette.position();
  if (!isnan(crans) && !isnan(precedent)) {
    // Bloqué à 0 et à CRANS_MAX
    cransBleu = constrain(cransBleu + crans - precedent, 0, CRANS_MAX);
  }
  precedent = crans;
  doses[BLEU] = (int)cransBleu * 255 / CRANS_MAX;
}

// Vrai si une dose a assez changé pour redessiner : une autre tranche de 8
bool dosesChangees() {
  for (int i = 0; i < 3; i++) {
    if (dosesAffichees[i] < 0 || doses[i] / 8 != dosesAffichees[i] / 8) {
      return true;
    }
  }
  return false;
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  anneau.clear();
  consigne("du rouge");
  curseurRouge.choose("Bouger le curseur du rouge");
  anneau.fill(dose(curseurRouge, 0), 0, 0);
  consigne("du vert");
  curseurVert.choose("Bouger le curseur du vert");
  precedent = molette.position();  // le bleu se compte à partir d'ici
}

void loop() {
  doses[ROUGE] = dose(curseurRouge, doses[ROUGE]);
  doses[VERT] = dose(curseurVert, doses[VERT]);
  lireBleu();
  if (dosesChangees()) {
    for (int i = 0; i < 3; i++) {
      dosesAffichees[i] = doses[i];
    }
    anneau.fill(doses[ROUGE], doses[VERT], doses[BLEU]);
    afficher();
  }
  delay(30);
}
