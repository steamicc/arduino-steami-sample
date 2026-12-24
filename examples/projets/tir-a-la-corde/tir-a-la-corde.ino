// Petit projet : un tir à la corde à deux.
//
// Deux joueurs sur la même carte : l'un appuie sur A, l'autre sur B, le plus
// vite possible. Le nœud de la corde avance d'un cran à chaque appui. Le
// premier qui l'amène de son côté a gagné ; MENU relance.
//
// getPresses() donne le nombre d'appuis depuis le dernier appel : aucun n'est
// perdu, même pendant que l'écran se dessine.
//
// Pour aller plus loin : donner un cran d'avance au joueur le plus lent.
//
// Matériel : les boutons A, B et MENU, l'écran et le buzzer de la carte, sur
// toutes les révisions.

#include <SteamiScreen.h>
#include <SteamiButtons.h>

const int CRANS = 15;  // appuis d'avance pour gagner

SteamiScreen ecran;
SteamiButtons boutons;

// Le nœud va de -CRANS (gagné par A) à CRANS (gagné par B).
void dessiner(int noeud) {
  int cx = ecran.centerX();
  int cy = ecran.centerY();
  int r = ecran.radius();
  int x = cx + noeud * r * 6 / (10 * CRANS);
  ecran.clear();
  ecran.circle(cx - 3 * r / 4, cy, r / 8, STEAMI_RED, true);
  ecran.circle(cx + 3 * r / 4, cy, r / 8, STEAMI_BLUE, true);
  ecran.rect(cx - 6 * r / 10, cy - 2, 12 * r / 10, 4, STEAMI_LIGHT, true);
  ecran.circle(x, cy, r / 12, STEAMI_WHITE, true);
  ecran.text("A", SteamiAt::W);
  ecran.text("B", SteamiAt::E);
}

void compterARebours() {
  const char* chiffres[] = {"3", "2", "1"};
  for (int i = 0; i < 3; i++) {
    ecran.clear();
    ecran.text(chiffres[i], SteamiAt::CENTER, STEAMI_WHITE, 4);
    ecran.show();
    tone(SPEAKER, 440, 100);
    delay(700);
  }
  tone(SPEAKER, 880, 300);
  boutons.getPresses(SteamiButton::A);  // oublier les appuis faits trop tôt
  boutons.getPresses(SteamiButton::B);
}

// Rend la position finale du nœud : -CRANS ou CRANS.
int jouer() {
  int noeud = 0;
  while (abs(noeud) < CRANS) {
    noeud += boutons.getPresses(SteamiButton::B);
    noeud -= boutons.getPresses(SteamiButton::A);
    noeud = constrain(noeud, -CRANS, CRANS);
    dessiner(noeud);
    ecran.show();
  }
  return noeud;
}

void annoncerGagnant(int noeud) {
  bool gagneParA = noeud < 0;
  Serial.println(gagneParA ? "Gagné par A" : "Gagné par B");
  tone(SPEAKER, 1320, 500);
  dessiner(noeud);
  if (gagneParA) {
    ecran.title("A gagne !", STEAMI_RED);
  } else {
    ecran.title("B gagne !", STEAMI_BLUE);
  }
  ecran.subtitle("MENU : rejouer");
  ecran.show();
}

void attendreMenu() {
  boutons.wasPressed(SteamiButton::MENU);  // oublier un appui trop tôt
  while (!boutons.wasPressed(SteamiButton::MENU)) {
    delay(50);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
}

// Un tour de loop() : une partie complète.
void loop() {
  compterARebours();
  int noeud = jouer();
  annoncerGagnant(noeud);
  attendreMenu();
}
