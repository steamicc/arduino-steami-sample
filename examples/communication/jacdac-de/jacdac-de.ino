// Dé à secouer Jacdac : secouer le module Accelerometer, au bout de son câble,
// lance le dé. Des faces défilent, puis la dernière reste. Le module Haptic
// Output vibre alors autant de fois que le dé a de points : on peut lire le
// résultat les yeux fermés.
//
// Pour aller plus loin : cacher l'écran, et deviner le tirage avec le vibreur
// seul.
//
// Matériel : les modules Accelerometer et Haptic Output du kit Jacdac B de
// KittenBot, branchés sur le connecteur Jacdac de la carte, et l'écran. Sans le
// vibreur, le dé marche quand même.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacAccelerometer capteur;
JacdacHaptic vibreur;

struct Point {
  int colonne, ligne;  // sur une grille de 3 sur 3
};

// Les points de chaque face
const Point POINTS[6][6] = {
  {{1, 1}},
  {{0, 0}, {2, 2}},
  {{0, 0}, {1, 1}, {2, 2}},
  {{0, 0}, {2, 0}, {0, 2}, {2, 2}},
  {{0, 0}, {2, 0}, {1, 1}, {0, 2}, {2, 2}},
  {{0, 0}, {2, 0}, {0, 1}, {2, 1}, {0, 2}, {2, 2}},
};

void dessiner(int valeur, const char* message = nullptr) {
  int cote = ecran.width() / 3;
  int gauche = ecran.centerX() - cote / 2;
  int haut = ecran.centerY() - cote / 2;
  ecran.clear();
  ecran.rect(gauche, haut, cote, cote, STEAMI_WHITE, true);
  for (int i = 0; i < valeur; i++) {
    Point p = POINTS[valeur - 1][i];
    int px = gauche + (2 * p.colonne + 1) * cote / 6;
    int py = haut + (2 * p.ligne + 1) * cote / 6;
    ecran.circle(px, py, cote / 12, valeur == 1 ? STEAMI_RED : STEAMI_BLACK, true);
  }
  if (message != nullptr) {
    ecran.subtitle(message, STEAMI_LIGHT);
  }
  ecran.show();
}

// Huit tirages de plus en plus lents ; seul le dernier compte.
int lancer() {
  randomSeed(micros());  // l'instant où l'on secoue change à chaque fois
  int valeur = 1;
  for (int i = 0; i < 8; i++) {
    valeur = random(1, 7);
    dessiner(valeur);
    delay(30 * i);
  }
  return valeur;
}

void setup() {
  Serial.begin(115200);  // un module absent y est signalé (J01)
  ecran.begin();
  dessiner(1, "Secouer le module");
}

void loop() {
  if (capteur.wasGesture(JacdacGesture::SHAKE)) {
    int tirage = lancer();
    Serial.print("Tirage : ");
    Serial.println(tirage);
    for (int i = 0; i < tirage; i++) {
      vibreur.vibrate(150);
      delay(400);
    }
    capteur.wasGesture(JacdacGesture::SHAKE);  // oublier une secousse faite pendant le lancer
  }
  delay(20);
}
