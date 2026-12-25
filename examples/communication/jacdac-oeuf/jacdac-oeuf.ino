// La course à l'œuf Jacdac. Porter le module Accelerometer comme un œuf dans une
// cuillère, pendant 30 secondes, sans le secouer. L'œuf a 8 points de solidité,
// les 8 LED vertes de l'anneau. Un petit choc en retire un, un gros choc trois,
// et le module Haptic vibre : l'œuf se fend. S'il tombe, il est cassé tout de
// suite. Au bout des 30 secondes, l'œuf est sauvé. Secouer le module lance la
// partie suivante.
//
// Matériel : le module RGB Ring du kit Jacdac A de KittenBot, les modules
// Accelerometer et Haptic Output du kit B, branchés sur le connecteur Jacdac de
// la carte, et une grande cuillère. Tenir la carte dans l'autre main. Rattraper
// le module s'il tombe !
//
// Pas encore essayé avec les vrais modules.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacAccelerometer oeuf;
JacdacHaptic vibreur;
JacdacRgbRing anneau;

const int N = 8;  // LED de l'anneau du kit A, et solidité de l'œuf
const int DUREE_S = 30;
const float PETIT = 0.4;  // choc, en g d'écart avec la pesanteur
const float GROS = 1.0;

const int NB_NOTES = 4;
const int VICTOIRE[NB_NOTES] = {784, 988, 1175, 1568};  // sol, si, ré, sol

void montrer(int solidite) {
  for (int i = 0; i < N; i++) {
    anneau.setPixel(i, 0, i < solidite ? 255 : 0, 0);
  }
  anneau.show();
}

void afficher(const char* message, SteamiRgb couleur, const char* conseil) {
  ecran.clear();
  ecran.title("L'OEUF");
  ecran.text(message, SteamiAt::CENTER, couleur, 2);
  ecran.subtitle(conseil, STEAMI_LIGHT);
  ecran.show();
}

// Une partie : rend la solidité qui reste, 0 si l'œuf est cassé.
int porter() {
  int solidite = N;
  montrer(solidite);
  oeuf.wasGesture(JacdacGesture::FREEFALL);  // oublier une chute d'avant
  unsigned long debut = millis();
  int montre = -1;  // les secondes que l'écran montre
  while (solidite > 0) {
    int reste = DUREE_S - (int)((millis() - debut) / 1000);
    if (reste <= 0) {
      break;
    }
    if (reste != montre) {
      char secondes[12];
      montre = reste;
      snprintf(secondes, sizeof(secondes), "%d s", reste);
      afficher(secondes, STEAMI_YELLOW, "Doucement !");
    }
    float choc = fabsf(oeuf.strength() - 1);  // au repos, la force vaut 1 g
    int perte = 0;
    if (oeuf.wasGesture(JacdacGesture::FREEFALL)) {
      perte = solidite;
    } else if (choc > GROS) {
      perte = 3;
    } else if (choc > PETIT) {  // faux pour NAN : le module est débranché
      perte = 1;
    }
    if (perte > 0) {
      solidite = max(solidite - perte, 0);
      montrer(solidite);
      vibreur.vibrate(100 + 100 * perte);
      tone(SPEAKER, 300, 150);
      delay(400);  // un seul choc à la fois
    }
    delay(20);
  }
  return solidite;
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
}

// Une partie
void loop() {
  montrer(N);
  for (int reste = 3; reste > 0; reste--) {
    char chiffre[12];
    snprintf(chiffre, sizeof(chiffre), "%d", reste);
    afficher(chiffre, STEAMI_LIGHT, "Se préparer");
    tone(SPEAKER, 660, 80);
    delay(900);
  }
  if (porter() > 0) {
    afficher("SAUVÉ !", STEAMI_GREEN, "Secouer : rejouer");
    for (int i = 0; i < NB_NOTES; i++) {
      tone(SPEAKER, VICTOIRE[i], 120);
      delay(130);
    }
  } else {
    afficher("CASSÉ", STEAMI_RED, "Secouer : rejouer");
    anneau.fill(255, 0, 0);
    vibreur.vibrate(800);
    tone(SPEAKER, 150, 600);
    delay(1000);
  }
  oeuf.wasGesture(JacdacGesture::SHAKE);  // oublier une secousse de la partie
  while (!oeuf.wasGesture(JacdacGesture::SHAKE)) {
    delay(50);
  }
}
