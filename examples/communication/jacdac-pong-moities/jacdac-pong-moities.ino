// Pong Jacdac, chacun sa moitié : un Pong pour deux où chacun défend la moitié
// du bord de l'écran rond, le joueur vert à gauche, le joueur jaune à droite,
// comme leurs scores. Chacun déplace sa raquette, un arc, avec son curseur, du
// bas au haut de sa moitié.
//
// L'endroit où la balle touche la raquette choisit sa direction : au milieu elle
// repart vers le centre, près d'un bout elle part de côté. Attention, elle peut
// alors revenir dans la même moitié ! Chaque renvoi l'accélère. Si elle sort de
// l'écran, celui dont c'est la moitié l'a manquée et l'autre joueur gagne un
// point ; le premier à 5 gagne. Le bouton A de la carte relance une partie.
//
// Les deux curseurs sont pareils : au démarrage, le croquis demande à chaque
// joueur de bouger le sien. choose() l'attache à sa raquette, quel que soit
// l'ordre des modules sur le câble.
//
// Pour aller vite, un arc est une suite de petits carrés dont les places sont
// calculées une fois au départ. Le croquis ne redessine que ceux qui changent
// et n'envoie à l'écran (showRows) que leurs lignes. La vitesse de la balle se
// compte en pixels par seconde : elle ne dépend pas du nombre d'images.
//
// Matériel : deux modules Slider de KittenBot, branchés sur le connecteur
// Jacdac de la carte.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
SteamiButtons boutons;
JacdacSlider curseurs[2];

const int GAGNE = 5;  // points pour gagner
const int VERT = 0;   // à gauche
const int JAUNE = 1;  // à droite
const char* const NOMS[2] = {"Vert", "Jaune"};
const SteamiRgb COULEURS[2] = {STEAMI_GREEN, STEAMI_YELLOW};

// Le tour de l'écran est coupé en 120 cases de 3 degrés, à partir du haut, dans
// le sens d'une montre : la moitié de droite va de 0 à 60, celle de gauche de
// 60 à 120.
const int CASES = 120;
const int LONGUEUR = 16;              // cases d'une raquette : 48 degrés
const int MARGE = LONGUEUR / 2 + 1;   // la raquette atteint les bouts de sa moitié sans en sortir

// Les dimensions du jeu suivent la taille de l'écran : mesurer() les calcule.
int centre;
int cote;    // côté du carré d'une case, en pixels
int r;       // rayon de la balle
int limite;  // la balle touche une raquette à cette distance du centre
int yScore;
int hScore;
float vitesseDepart;  // en pixels par seconde

// Le coin de chaque case
int16_t coinX[CASES];
int16_t coinY[CASES];

void mesurer() {
  int taille = ecran.width();
  centre = taille / 2;
  cote = max(3, taille / 40);
  r = max(2, taille / 60);
  int rayon = centre - cote;  // du centre de l'écran au milieu d'une case
  limite = rayon - cote - r;
  hScore = ecran.textHeight();
  yScore = centre - hScore / 2;
  vitesseDepart = taille * 0.4f;
  for (int c = 0; c < CASES; c++) {
    float angle = radians(c * 360.0f / CASES);
    coinX[c] = (int)(centre + rayon * sinf(angle) - cote / 2.0f + 0.5f);
    coinY[c] = (int)(centre - rayon * cosf(angle) - cote / 2.0f + 0.5f);
  }
}

// La case fait-elle partie de la raquette qui a ce milieu ?
bool dansArc(int c, int milieu) {
  return abs(c - milieu) <= LONGUEUR / 2;
}

void colorierCase(int c, SteamiRgb couleur) {
  ecran.rect(coinX[c], coinY[c], cote, cote, couleur, true);
}

void colorierArc(int joueur, int milieu) {
  for (int c = milieu - LONGUEUR / 2; c <= milieu + LONGUEUR / 2; c++) {
    colorierCase(c, COULEURS[joueur]);
  }
}

// Envoie à l'écran les lignes des cases d'un arc qui ne sont pas dans l'autre.
void envoyer(int arc, int autre) {
  int haut = ecran.height();
  int bas = -1;
  for (int c = arc - LONGUEUR / 2; c <= arc + LONGUEUR / 2; c++) {
    if (!dansArc(c, autre)) {
      haut = min(haut, (int)coinY[c]);
      bas = max(bas, coinY[c] + cote);
    }
  }
  if (bas > haut) {
    ecran.showRows(haut, bas - haut);
  }
}

// Déplace une raquette : n'efface et n'envoie que les cases qui changent.
void deplacer(int joueur, int avant, int apres) {
  for (int c = avant - LONGUEUR / 2; c <= avant + LONGUEUR / 2; c++) {
    if (!dansArc(c, apres)) {
      colorierCase(c, STEAMI_BLACK);
    }
  }
  colorierArc(joueur, apres);
  envoyer(avant, apres);
  envoyer(apres, avant);
}

// La case du milieu de la raquette, pour un curseur de 0 (en bas) à 100 (en haut)
int placer(int joueur, float position) {
  // Arrondi au plus proche : au bout de sa course, le curseur donne 99,6 et non 100.
  int chemin = (int)(position * (CASES / 2 - 2 * MARGE) / 100 + 0.5f);
  return joueur == VERT ? CASES / 2 + MARGE + chemin : CASES / 2 - MARGE - chemin;
}

// Ce que la balle peut effacer en passant : les scores, les raquettes et les repères
void dessinerTerrain(const int scores[2], const int raquettes[2]) {
  const int places[2] = {centre * 2 / 3, centre * 4 / 3};
  char texte[12];
  for (int j = 0; j < 2; j++) {
    snprintf(texte, sizeof(texte), "%d", scores[j]);
    ecran.text(texte, places[j] - ecran.textWidth(texte) / 2, yScore, COULEURS[j]);
    colorierArc(j, raquettes[j]);
  }
  // Deux traits, en haut et en bas, séparent les deux moitiés.
  ecran.rect(centre - 1, 0, 2, 2 * cote, STEAMI_GRAY, true);
  ecran.rect(centre - 1, ecran.height() - 2 * cote, 2, 2 * cote, STEAMI_GRAY, true);
}

void consigne(int joueur) {
  ecran.clear();
  ecran.title(joueur == VERT ? "GAUCHE" : "DROITE");
  ecran.value(NOMS[joueur], nullptr, COULEURS[joueur]);
  ecran.subtitle("Bouger", "son curseur");
  ecran.show();
}

// Joue une balle, lancée vers la moitié de joueur ; rend celui qui l'a manquée.
int jouerBalle(const int scores[2], int joueur) {
  int raquettes[2] = {placer(VERT, 50), placer(JAUNE, 50)};
  ecran.clear();
  dessinerTerrain(scores, raquettes);
  ecran.show();
  float x = centre;
  float y = centre;
  float vitesse = vitesseDepart;
  float direction = radians((joueur == VERT ? 270 : 90) + random(-60, 61));
  float vx = vitesse * sinf(direction);
  float vy = -vitesse * cosf(direction);
  float ancienne = 0;  // la distance de la balle au centre, à l'image d'avant
  unsigned long avant = millis();

  while (true) {
    // Avancer du temps écoulé, en secondes.
    unsigned long maintenant = millis();
    float duree = min(maintenant - avant, 100UL) / 1000.0f;
    avant = maintenant;
    int haut = (int)y - r;
    ecran.circle((int)x, (int)y, r, STEAMI_BLACK, true);
    x += vx * duree;
    y += vy * duree;

    for (int j = 0; j < 2; j++) {
      float position = curseurs[j].position();
      if (isnan(position)) {  // le curseur est débranché : la raquette attend
        continue;
      }
      int nouvelle = placer(j, position);
      if (nouvelle != raquettes[j]) {
        deplacer(j, raquettes[j], nouvelle);
        raquettes[j] = nouvelle;
      }
    }

    // La balle arrive au bord : la raquette de cette moitié est-elle là ?
    float distance = hypotf(x - centre, y - centre);
    bool renvoyee = false;
    if (ancienne < limite && distance >= limite) {
      joueur = x < centre ? VERT : JAUNE;
      float angle = degrees(atan2f(x - centre, centre - y));  // 0 en haut
      if (angle < 0) {
        angle += 360;
      }
      // Du milieu de la raquette à la balle, en cases
      float ecart = angle * CASES / 360 - raquettes[joueur];
      if (fabsf(ecart) <= LONGUEUR / 2 + 1) {
        x = centre + limite * sinf(radians(angle));
        y = centre - limite * cosf(radians(angle));
        distance = limite;
        vitesse = min(vitesse * 1.06f, 3 * vitesseDepart);
        // Du milieu, elle repart vers le centre ; d'un bout, à 40 degrés de côté.
        direction = radians(angle + 180 - 80 * ecart / LONGUEUR);
        vx = vitesse * sinf(direction);
        vy = -vitesse * cosf(direction);
        renvoyee = true;
      }
    }

    // Redessiner ce que la balle a pu effacer, puis la balle, et envoyer ces lignes.
    int bas = max(haut, (int)y - r) + 2 * r;
    haut = min(haut, (int)y - r);
    if (max(ancienne, distance) >= limite || (haut < yScore + hScore && bas >= yScore)) {
      dessinerTerrain(scores, raquettes);
    }
    ancienne = distance;
    ecran.circle((int)x, (int)y, r, STEAMI_WHITE, true);
    ecran.showRows(haut, bas - haut + 1);
    if (distance > centre + r) {  // la balle est sortie de l'écran
      return joueur;
    }
    if (renvoyee) {
      tone(SPEAKER, joueur == VERT ? 880 : 660, 30);
    }
    delay(5);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  mesurer();
  consigne(VERT);
  curseurs[VERT].choose("Joueur vert : bouger son curseur");
  consigne(JAUNE);
  curseurs[JAUNE].choose("Joueur jaune : bouger son curseur");
  randomSeed(micros());  // le moment du geste : jamais deux fois la même partie
}

// Une partie
void loop() {
  int scores[2] = {0, 0};
  int perdant = random(2);
  while (scores[VERT] < GAGNE && scores[JAUNE] < GAGNE) {
    perdant = jouerBalle(scores, perdant);  // la balle suivante va vers celui qui a manqué
    scores[1 - perdant]++;
    tone(SPEAKER, 150, 400);
    delay(1200);
  }
  int gagnant = 1 - perdant;
  char texte[24];
  snprintf(texte, sizeof(texte), "%d-%d", scores[gagnant], scores[perdant]);
  ecran.clear();
  ecran.title(NOMS[gagnant], COULEURS[gagnant]);
  ecran.value(texte, nullptr, COULEURS[gagnant]);
  ecran.subtitle("gagne !", "A : rejouer");
  ecran.show();
  boutons.wasPressed(SteamiButton::A);  // oublier un appui fait pendant la partie
  while (!boutons.wasPressed(SteamiButton::A)) {
    delay(50);
  }
}
