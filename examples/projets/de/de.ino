// Petit projet : un dé à secouer.
//
// Secouer la carte lance le dé : des faces défilent, puis la dernière reste,
// avec ses points. A passe d'un dé à deux dés, B montre combien de fois chaque
// total est sorti.
//
// Avec un dé, les six bâtons grandissent à peu près ensemble. Avec deux dés, le
// 7 sort plus souvent : six lancers sur 36 le donnent, un seul donne 2.
//
// Pour aller plus loin : lancer 50 fois avec deux dés, et comparer les bâtons à
// ceux d'un camarade.
//
// Matériel : l'accéléromètre, l'écran et les boutons A et B de la carte, sur
// toutes les révisions.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiAccelerometer.h>

SteamiScreen ecran;
SteamiButtons boutons;
SteamiAccelerometer accelerometre;

struct Point {
  int colonne, ligne;  // sur une grille de 3 sur 3
};

// Les points de chaque face, dans l'ordre où ils s'ajoutent
const Point POINTS[6][6] = {
  {{1, 1}},
  {{0, 0}, {2, 2}},
  {{0, 0}, {1, 1}, {2, 2}},
  {{0, 0}, {2, 0}, {0, 2}, {2, 2}},
  {{0, 0}, {2, 0}, {1, 1}, {0, 2}, {2, 2}},
  {{0, 0}, {2, 0}, {0, 1}, {2, 1}, {0, 2}, {2, 2}},
};

int nombreDeDes = 1;
int des[2] = {1, 1};
int sorties[13];  // combien de fois chaque total est sorti, de 1 à 12

int total() {
  return nombreDeDes == 1 ? des[0] : des[0] + des[1];
}

void dessinerDe(int x, int cote, int valeur) {
  int haut = ecran.centerY() - cote / 2;
  ecran.rect(x, haut, cote, cote, STEAMI_WHITE, true);
  for (int i = 0; i < valeur; i++) {
    Point p = POINTS[valeur - 1][i];
    int px = x + (2 * p.colonne + 1) * cote / 6;
    int py = haut + (2 * p.ligne + 1) * cote / 6;
    ecran.circle(px, py, cote / 12, valeur == 1 ? STEAMI_RED : STEAMI_BLACK, true);
  }
}

void dessinerLancer() {
  int cote = ecran.width() / 3;
  int cx = ecran.centerX();
  ecran.clear();
  if (nombreDeDes == 1) {
    dessinerDe(cx - cote / 2, cote, des[0]);
  } else {
    int ecart = cote / 8;
    dessinerDe(cx - cote - ecart / 2, cote, des[0]);
    dessinerDe(cx + ecart / 2, cote, des[1]);
    char texte[12];
    snprintf(texte, sizeof(texte), "Total %d", total());
    ecran.subtitle(texte);
  }
  ecran.show();
}

void dessinerBatons() {
  int premier = nombreDeDes;
  int dernier = 6 * nombreDeDes;
  int colonnes = dernier - premier + 1;
  int largeur = ecran.width() * 6 / 10 / colonnes;
  int gauche = ecran.centerX() - colonnes * largeur / 2;
  int bas = ecran.centerY() + ecran.height() / 5;
  int plusGrand = 1;
  int lancers = 0;
  for (int i = 0; i < 13; i++) {
    plusGrand = max(plusGrand, sorties[i]);
    lancers += sorties[i];
  }
  ecran.clear();
  ecran.title("Sorties");
  for (int i = 0; i < colonnes; i++) {
    int hauteur = sorties[premier + i] * ecran.height() * 4 / 10 / plusGrand;
    ecran.rect(gauche + i * largeur, bas - hauteur, largeur - 2, hauteur + 1, STEAMI_YELLOW, true);
  }
  char bornes[12];
  char compte[20];
  snprintf(bornes, sizeof(bornes), "%d à %d", premier, dernier);
  snprintf(compte, sizeof(compte), "%d lancers", lancers);
  ecran.subtitle(bornes, compte);
  ecran.show();
}

// Huit tirages de plus en plus lents ; seul le dernier compte.
void lancer() {
  randomSeed(micros());  // l'instant où l'on secoue change à chaque fois
  for (int i = 0; i < 8; i++) {
    for (int j = 0; j < nombreDeDes; j++) {
      des[j] = random(1, 7);
    }
    dessinerLancer();
    delay(30 * i);
  }
  sorties[total()]++;
  Serial.print("Lancer : [");
  Serial.print(des[0]);
  if (nombreDeDes == 2) {
    Serial.print(", ");
    Serial.print(des[1]);
  }
  Serial.println("]");
}

void changerDeNombre() {
  nombreDeDes = 3 - nombreDeDes;
  for (int i = 0; i < 13; i++) {
    sorties[i] = 0;
  }
  des[0] = 1;
  des[1] = 1;
  dessinerLancer();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  accelerometre.begin();
  dessinerLancer();
  Serial.println("Secouer la carte");
}

void loop() {
  if (accelerometre.isShaken()) {
    lancer();
  }
  if (boutons.wasPressed(SteamiButton::A)) {
    changerDeNombre();
  }
  if (boutons.wasPressed(SteamiButton::B)) {
    dessinerBatons();
  }
  delay(20);
}
