// Roue de la chance Jacdac : une lumière blanche tourne sur l'anneau de LED, et
// une LED verte marque la cible. Appuyer sur le bouton carré quand la lumière
// passe sur la cible : un point, une nouvelle cible, et la roue accélère.
// Appuyer à côté coûte une vie, sur trois. L'écran affiche le score et les
// vies. À la fin de la partie, un appui en relance une.
//
// Matériel : les modules RGB Ring et Keycap Button du kit Jacdac A de
// KittenBot, branchés sur le connecteur Jacdac de la carte.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacRgbRing anneau;
JacdacKeycapButton bouton;

const int NB_LED = 8;  // LED de l'anneau du kit A

void afficher(int score, int vies, const char* message) {
  char texte[16];
  snprintf(texte, sizeof(texte), "Vies : %d", vies);
  ecran.clear();
  ecran.title("ROUE");
  ecran.value(score, nullptr, SteamiAt::CENTER, "Score", STEAMI_WHITE);
  ecran.subtitle(texte, message, STEAMI_LIGHT);
  ecran.show();
}

// La lumière en blanc, la cible en vert
void dessiner(int point, int cible) {
  for (int i = 0; i < NB_LED; i++) {
    if (i == point) {
      anneau.setPixel(i, 255, 255, 255);
    } else if (i == cible) {
      anneau.setPixel(i, 0, 255, 0);
    } else {
      anneau.setPixel(i, 0, 0, 0);
    }
  }
  anneau.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  anneau.isConnected();  // cherche les deux modules sur le câble
  bouton.isConnected();
}

// Une partie
void loop() {
  int score = 0;
  int vies = 3;
  int attente = 250;     // ms par LED : la roue accélère à chaque point
  randomSeed(micros());  // le moment dépend des modules, puis de l'appui
  int cible = random(NB_LED);
  int point = 0;
  afficher(score, vies, "Appuyer sur le vert");
  bouton.wasPressed();  // oublier un appui fait avant la partie
  while (vies > 0) {
    dessiner(point, cible);
    delay(attente);
    if (bouton.wasPressed()) {  // un appui pendant que la lumière était là
      if (point == cible) {
        score++;
        attente = max(50, attente * 85 / 100);
        randomSeed(micros());  // le moment de l'appui
        cible = random(NB_LED);
        tone(SPEAKER, 1500, 80);
      } else {
        vies--;
        tone(SPEAKER, 150, 300);
        anneau.fill(255, 0, 0);
        delay(300);
      }
      afficher(score, vies, "Appuyer sur le vert");
    }
    point = (point + 1) % NB_LED;
  }
  afficher(score, 0, "Perdu ! Appuyer");
  anneau.clear();
  bouton.wasPressed();  // oublier un appui fait pendant la partie
  while (!bouton.wasPressed()) {
    delay(50);
  }
}
