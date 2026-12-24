// Pong circulaire Jacdac : un Pong pour deux où les raquettes sont des arcs qui
// tournent au bord de l'écran rond, un vert et un jaune. Il est fait pour deux
// boutons rotatifs, un par joueur : ils tournent sans fin, comme les arcs. Avec
// un seul bouton rotatif, le joueur jaune prend le curseur : d'un bout à
// l'autre, il fait faire un tour complet à son arc.
//
// Chacun renvoie la balle à son tour : elle a la couleur de celui qui doit la
// renvoyer. Si elle sort de l'écran, l'autre joueur gagne un point ; le premier
// à 5 gagne. Les deux arcs arrêtent la balle : celui qui vient de jouer a
// intérêt à s'écarter, car s'il la renvoie encore, elle garde sa couleur et
// sauve son adversaire mal placé. Chaque renvoi accélère la balle. Un appui sur
// un bouton rotatif relance une partie.
//
// Les deux boutons sont pareils : au démarrage, le croquis demande à chaque
// joueur de tourner le sien. choose() l'attache à son arc, quel que soit
// l'ordre des modules sur le câble.
//
// Pour aller vite, un arc est une suite de petits carrés dont les places sont
// calculées une fois au départ. Le croquis ne redessine que ceux qui changent
// et n'envoie à l'écran (showRows) que leurs lignes. La vitesse de la balle se
// compte en pixels par seconde : elle ne dépend pas du nombre d'images.
//
// Matériel : deux modules Rotary Button de KittenBot (conseillé), ou un Rotary
// Button et un Slider, branchés sur le connecteur Jacdac de la carte.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacRotaryButton rotatifVert;
JacdacRotaryButton rotatifJaune;
JacdacSlider curseurJaune;  // quand il n'y a qu'un bouton rotatif
bool deuxRotatifs = false;

const int GAGNE = 5;  // points pour gagner
const int VERT = 0;
const int JAUNE = 1;
const char* const NOMS[2] = {"Vert", "Jaune"};
const SteamiRgb COULEURS[2] = {STEAMI_GREEN, STEAMI_YELLOW};
const uint32_t TOURNER = 0x10FA29C9;  // le service Jacdac d'un bouton qui tourne

// Le tour de l'écran est coupé en 120 cases de 3 degrés, à partir du haut, dans
// le sens d'une montre.
const int CASES = 120;
const int LONGUEUR = 20;  // cases d'un arc : 60 degrés
const int CRAN = 4;       // cases par cran du bouton rotatif

// Les dimensions du jeu suivent la taille de l'écran : mesurer() les calcule.
int centre;
int cote;        // côté du carré d'une case, en pixels
int r;           // rayon de la balle
int limites[2];  // la balle touche l'arc d'un joueur à cette distance du centre
int yScore;
int hScore;
float vitesseDepart;  // en pixels par seconde

// Le coin de chaque case, sur l'anneau de chaque joueur
int16_t coinX[2][CASES];
int16_t coinY[2][CASES];

void mesurer() {
  int taille = ecran.width();
  centre = taille / 2;
  cote = max(3, taille / 40);
  r = max(2, taille / 60);
  hScore = ecran.textHeight();
  yScore = centre - hScore / 2;
  vitesseDepart = taille * 0.35f;
  // Deux anneaux voisins, le vert dehors : les arcs se croisent sans se cacher.
  const int rayons[2] = {centre - cote, centre - cote * 5 / 2};
  for (int j = 0; j < 2; j++) {
    limites[j] = rayons[j] - cote - r;
    for (int c = 0; c < CASES; c++) {
      float angle = radians(c * 360.0f / CASES);
      coinX[j][c] = (int)(centre + rayons[j] * sinf(angle) - cote / 2.0f + 0.5f);
      coinY[j][c] = (int)(centre - rayons[j] * cosf(angle) - cote / 2.0f + 0.5f);
    }
  }
}

// Ramène un numéro de case entre 0 et 119.
int tour(int c) {
  return ((c % CASES) + CASES) % CASES;
}

// La case fait-elle partie de l'arc qui a ce milieu ?
bool dansArc(int c, int milieu) {
  return tour(c - milieu + LONGUEUR / 2) <= LONGUEUR;
}

void colorierCase(int joueur, int c, SteamiRgb couleur) {
  ecran.rect(coinX[joueur][c], coinY[joueur][c], cote, cote, couleur, true);
}

void colorierArc(int joueur, int milieu) {
  for (int i = 0; i <= LONGUEUR; i++) {
    colorierCase(joueur, tour(milieu - LONGUEUR / 2 + i), COULEURS[joueur]);
  }
}

// Envoie à l'écran les lignes des cases d'un arc qui ne sont pas dans l'autre.
void envoyer(int joueur, int arc, int autre) {
  int haut = ecran.height();
  int bas = -1;
  for (int i = 0; i <= LONGUEUR; i++) {
    int c = tour(arc - LONGUEUR / 2 + i);
    if (!dansArc(c, autre)) {
      haut = min(haut, (int)coinY[joueur][c]);
      bas = max(bas, coinY[joueur][c] + cote);
    }
  }
  if (bas > haut) {
    ecran.showRows(haut, bas - haut);
  }
}

// Déplace un arc : efface les cases quittées, colorie les autres, n'envoie que
// ce qui change.
void deplacer(int joueur, int avant, int apres) {
  for (int i = 0; i <= LONGUEUR; i++) {
    int c = tour(avant - LONGUEUR / 2 + i);
    if (!dansArc(c, apres)) {
      colorierCase(joueur, c, STEAMI_BLACK);
    }
  }
  colorierArc(joueur, apres);
  envoyer(joueur, avant, apres);
  envoyer(joueur, apres, avant);
}

// L'arc qui a ce milieu est-il devant la balle ?
bool couvre(int milieu, float x, float y) {
  float angle = degrees(atan2f(x - centre, centre - y));  // 0 en haut, dans le sens d'une montre
  // L'écart entre la balle et le milieu de l'arc, de 0 à la moitié du tour
  float ecart = fabsf(angle * CASES / 360 - milieu);
  while (ecart > CASES / 2) {
    ecart = fabsf(ecart - CASES);
  }
  return ecart <= LONGUEUR / 2 + 1;
}

void consigne(int joueur) {
  ecran.clear();
  ecran.title("PONG ROND");
  ecran.value(NOMS[joueur], nullptr, COULEURS[joueur]);
  ecran.subtitle("Tourner", "son bouton");
  ecran.show();
}

// Attache un module à chaque joueur : deux boutons rotatifs, ou un seul et le curseur.
void choisirModules() {
  consigne(VERT);
  rotatifVert.choose("Joueur vert : tourner son bouton");
  int rotatifs = 0;
  for (size_t i = 0; i < Jacdac.deviceCount(); i++) {
    if (Jacdac.device(i).index(TOURNER) >= 0) {
      rotatifs++;
    }
  }
  deuxRotatifs = rotatifs > 1;
  if (deuxRotatifs) {
    consigne(JAUNE);
    rotatifJaune.choose("Joueur jaune : tourner son bouton");
  }
}

// La position du module d'un joueur, NAN s'il est débranché.
float lireModule(int joueur) {
  if (joueur == VERT) {
    return rotatifVert.position();
  }
  return deuxRotatifs ? rotatifJaune.position() : curseurJaune.position();
}

void ecrireScores(const int scores[2]) {
  const int places[2] = {centre * 2 / 3, centre * 4 / 3};
  char texte[12];
  for (int j = 0; j < 2; j++) {
    snprintf(texte, sizeof(texte), "%d", scores[j]);
    ecran.text(texte, places[j] - ecran.textWidth(texte) / 2, yScore, COULEURS[j]);
  }
}

// Joue une balle, que joueur doit renvoyer en premier ; rend celui qui l'a manquée.
int jouerBalle(const int scores[2], int joueur) {
  int arcs[2] = {CASES * 3 / 4, CASES / 4};  // la case du milieu de chaque arc
  float lues[2] = {lireModule(VERT), lireModule(JAUNE)};
  ecran.clear();
  ecrireScores(scores);
  colorierArc(VERT, arcs[VERT]);
  colorierArc(JAUNE, arcs[JAUNE]);
  ecran.show();
  float x = centre;
  float y = centre;
  float vitesse = vitesseDepart;
  float direction = radians(random(360));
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

    // Les raquettes
    for (int j = 0; j < 2; j++) {
      float position = lireModule(j);
      if (isnan(position)) {  // le module est débranché : l'arc attend
        continue;
      }
      int nouveau = arcs[j];
      if (j == JAUNE && !deuxRotatifs) {
        nouveau = tour((int)(position * CASES / 100));
      } else if (!isnan(lues[j])) {
        nouveau = tour(arcs[j] + (int)(position - lues[j]) * CRAN);
      }
      lues[j] = position;
      if (nouveau != arcs[j]) {
        deplacer(j, arcs[j], nouveau);
        arcs[j] = nouveau;
      }
    }

    // La balle arrive au bord : elle rencontre l'anneau jaune, puis le vert.
    float distance = hypotf(x - centre, y - centre);
    bool renvoyee = false;
    for (int j = JAUNE; j >= VERT && !renvoyee; j--) {
      bool passe = ancienne < limites[j] && distance >= limites[j];
      if (passe && couvre(arcs[j], x, y)) {
        int touche = j;
        if (couvre(arcs[joueur], x, y)) {
          touche = joueur;  // les deux arcs sont là : la balle est à celui qui l'attendait
        }
        float angle = atan2f(x - centre, centre - y);
        distance = limites[touche];
        x = centre + distance * sinf(angle);
        y = centre - distance * cosf(angle);
        vitesse = min(vitesse * 1.06f, 3 * vitesseDepart);
        // Elle repart vers le centre, un peu de côté : l'autre joueur doit bouger.
        direction = angle + radians(180 + random(-50, 51));
        vx = vitesse * sinf(direction);
        vy = -vitesse * cosf(direction);
        joueur = 1 - touche;  // au tour de celui qui n'a pas touché la balle
        renvoyee = true;
      }
    }

    if (max(ancienne, distance) >= limites[JAUNE]) {  // la balle a pu passer sur les arcs
      colorierArc(VERT, arcs[VERT]);
      colorierArc(JAUNE, arcs[JAUNE]);
    }
    ancienne = distance;

    // La balle, et les lignes où elle était et où elle est
    int bas = max(haut, (int)y - r) + 2 * r;
    haut = min(haut, (int)y - r);
    if (haut < yScore + hScore && bas >= yScore) {
      ecrireScores(scores);  // la balle a pu passer dessus
    }
    ecran.circle((int)x, (int)y, r, COULEURS[joueur], true);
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
  mesurer();
  choisirModules();
  randomSeed(micros());  // le moment du geste : jamais deux fois la même partie
}

// Vrai si l'un des boutons rotatifs a été appuyé depuis le dernier appel
bool appui() {
  bool vert = rotatifVert.wasPressed();
  bool jaune = deuxRotatifs && rotatifJaune.wasPressed();
  return vert || jaune;
}

// Une partie
void loop() {
  int scores[2] = {0, 0};
  int perdant = VERT;
  while (scores[VERT] < GAGNE && scores[JAUNE] < GAGNE) {
    perdant = jouerBalle(scores, perdant);  // celui qui a manqué commence la balle suivante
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
  ecran.subtitle("gagne !", "Appui : rejouer");
  ecran.show();
  appui();  // oublier les appuis faits pendant la partie
  while (!appui()) {
    delay(50);
  }
}
