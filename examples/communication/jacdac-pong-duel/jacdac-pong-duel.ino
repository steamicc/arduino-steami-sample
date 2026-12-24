// Pong Jacdac à deux joueurs, sur tout l'écran rond : la raquette verte est en
// haut, la jaune en bas. Il est fait pour deux curseurs, un par joueur. Avec un
// seul curseur, le joueur vert prend le bouton rotatif.
//
// La balle rebondit sur les bords du disque et accélère à chaque renvoi.
// L'endroit où elle touche la raquette choisit sa direction : au milieu elle
// repart droit, près d'un bout elle part de côté. Une balle manquée donne un
// point à l'autre joueur ; le premier à 5 gagne. Le bouton A de la carte
// relance une partie.
//
// Les deux curseurs sont pareils : au démarrage, le croquis demande à chaque
// joueur de bouger le sien. choose() l'attache à sa raquette, quel que soit
// l'ordre des modules sur le câble.
//
// Pour aller vite, le croquis n'envoie à l'écran (showRows) que les lignes où
// quelque chose bouge. La vitesse de la balle se compte en pixels par seconde :
// elle ne dépend pas du nombre d'images.
//
// Matériel : deux modules Slider de KittenBot (conseillé), ou un Slider et un
// Rotary Button, branchés sur le connecteur Jacdac de la carte.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
SteamiButtons boutons;
JacdacSlider curseurJaune;
JacdacSlider curseurVert;
JacdacRotaryButton rotatifVert;  // quand il n'y a qu'un curseur
bool deuxCurseurs = false;

const int GAGNE = 5;  // points pour gagner
const int JAUNE = 0;  // en bas
const int VERT = 1;   // en haut
const char* const NOMS[2] = {"Jaune", "Vert"};
const SteamiRgb COULEURS[2] = {STEAMI_YELLOW, STEAMI_GREEN};
const uint32_t BOUGER = 0x1F274746;  // le service Jacdac d'un curseur

// Les dimensions du jeu suivent la taille de l'écran : mesurer() les calcule.
int centre;
int rayon;      // le terrain : tout le disque
int r;          // rayon de la balle
int limite;     // la balle rebondit quand elle est à cette distance du centre
int largeur;    // les raquettes
int epaisseur;
int lignes[2];  // le haut de chaque raquette
int gauche;     // les raquettes vont de gauche à droite
int droite;
int cran;       // pixels par cran du bouton rotatif
int yScore;
int hScore;
float vitesseDepart;  // en pixels par seconde

struct Balle {
  float x, y;    // sa place
  float vx, vy;  // sa vitesse, en pixels par seconde
};

void mesurer() {
  int taille = ecran.width();
  centre = taille / 2;
  rayon = centre - 1;
  r = max(2, taille / 60);
  limite = rayon - r - 2;
  largeur = taille / 5;
  epaisseur = max(3, taille / 60);
  lignes[JAUNE] = centre + rayon * 7 / 10;
  lignes[VERT] = 2 * centre - lignes[JAUNE] - epaisseur;  // en symétrie
  float bas = lignes[JAUNE] + epaisseur - centre;
  int demi = (int)sqrtf(rayon * rayon - bas * bas) - 2;  // du centre au bord, à cette hauteur
  gauche = centre - demi;
  droite = centre + demi - largeur;
  cran = taille / 24;
  hScore = ecran.textHeight();
  yScore = centre - hScore / 2;
  vitesseDepart = taille * 0.45f;
}

void consigne(int joueur) {
  ecran.clear();
  ecran.title("PONG");
  ecran.value(NOMS[joueur], nullptr, COULEURS[joueur]);
  ecran.subtitle("Bouger", "son curseur");
  ecran.show();
}

// Attache un module à chaque joueur : deux curseurs, ou un seul et le bouton rotatif.
void choisirModules() {
  consigne(JAUNE);
  curseurJaune.choose("Joueur jaune : bouger son curseur");
  int curseurs = 0;
  for (size_t i = 0; i < Jacdac.deviceCount(); i++) {
    if (Jacdac.device(i).index(BOUGER) >= 0) {
      curseurs++;
    }
  }
  deuxCurseurs = curseurs > 1;
  if (deuxCurseurs) {
    consigne(VERT);
    curseurVert.choose("Joueur vert : bouger son curseur");
  }
}

// La position du module d'un joueur, NAN s'il est débranché.
float lireModule(int joueur) {
  if (joueur == JAUNE) {
    return curseurJaune.position();
  }
  return deuxCurseurs ? curseurVert.position() : rotatifVert.position();
}

// Le vert à gauche, le jaune à droite, à mi-hauteur.
void ecrireScores(const int scores[2]) {
  char texte[12];
  int x = centre - ecran.textWidth("0") / 2;
  snprintf(texte, sizeof(texte), "%d", scores[VERT]);
  ecran.text(texte, x - centre * 2 / 3, yScore, COULEURS[VERT]);
  snprintf(texte, sizeof(texte), "%d", scores[JAUNE]);
  ecran.text(texte, x + centre * 2 / 3, yScore, COULEURS[JAUNE]);
}

// Rebond sur le bord rond : la vitesse se retourne le long du rayon.
void rebondir(Balle& b) {
  float nx = b.x - centre;
  float ny = b.y - centre;
  float distance = sqrtf(nx * nx + ny * ny);
  nx /= distance;
  ny /= distance;
  float versLeBord = b.vx * nx + b.vy * ny;
  if (versLeBord > 0) {
    b.vx -= 2 * versLeBord * nx;
    b.vy -= 2 * versLeBord * ny;
  }
  float vitesse = sqrtf(b.vx * b.vx + b.vy * b.vy);
  if (fabsf(b.vy) < vitesse / 4) {  // presque à plat, elle n'irait plus vers un joueur
    b.vy = b.vy > 0 ? vitesse / 4 : -vitesse / 4;
  }
  b.x = centre + nx * limite;
  b.y = centre + ny * limite;
}

// Joue une balle, lancée vers un joueur ; rend celui qui l'a manquée.
int jouerBalle(const int scores[2], int vers) {
  ecran.clear();
  ecran.circle(centre, centre, rayon, STEAMI_DARK);
  ecrireScores(scores);
  ecran.show();
  int raquettes[2] = {centre - largeur / 2, centre - largeur / 2};
  float lue = lireModule(VERT);  // le bouton rotatif compte à partir d'ici
  float vitesse = vitesseDepart;
  Balle b;
  b.x = centre;
  b.y = centre;
  b.vx = vitesse * (random(2) == 0 ? -0.5f : 0.5f);
  b.vy = vitesse * (vers == JAUNE ? 0.85f : -0.85f);
  bool manquee = false;
  unsigned long avant = millis();

  while (true) {
    // Effacer ce qui va bouger.
    int haut = (int)b.y - r;
    ecran.circle((int)b.x, (int)b.y, r, STEAMI_BLACK, true);
    for (int j = 0; j < 2; j++) {
      ecran.rect(raquettes[j], lignes[j], largeur, epaisseur, STEAMI_BLACK, true);
    }

    // Avancer du temps écoulé, en secondes.
    unsigned long maintenant = millis();
    float duree = min(maintenant - avant, 100UL) / 1000.0f;
    avant = maintenant;
    for (int j = 0; j < 2; j++) {
      float position = lireModule(j);
      if (isnan(position)) {  // le module est débranché : la raquette attend
        continue;
      }
      if (j == JAUNE || deuxCurseurs) {
        raquettes[j] = gauche + (int)(position * (droite - gauche) / 100);
      } else {
        if (!isnan(lue)) {
          raquettes[j] = constrain(raquettes[j] + (int)(position - lue) * cran, gauche, droite);
        }
        lue = position;
      }
    }
    b.x += b.vx * duree;
    b.y += b.vy * duree;
    bool renvoyee = false;
    int joueur = b.vy > 0 ? JAUNE : VERT;  // celui vers qui va la balle
    bool atteinte = joueur == JAUNE ? b.y + r >= lignes[JAUNE]
                                    : b.y - r <= lignes[VERT] + epaisseur;
    if (atteinte && !manquee) {
      // Du milieu de la raquette à la balle
      float ecart = b.x - (raquettes[joueur] + largeur / 2.0f);
      if (fabsf(ecart) <= largeur / 2.0f + r) {
        vitesse = min(vitesse * 1.08f, 3 * vitesseDepart);  // la balle accélère
        float angle = 2 * ecart / largeur;
        b.vx = vitesse * sinf(angle);
        b.vy = vitesse * cosf(angle);
        if (joueur == JAUNE) {
          b.y = lignes[JAUNE] - r - 1;
          b.vy = -b.vy;  // elle remonte
        } else {
          b.y = lignes[VERT] + epaisseur + r + 1;
        }
        renvoyee = true;
      } else {
        manquee = true;
      }
    }
    float distance = hypotf(b.x - centre, b.y - centre);
    if (distance > limite && !manquee) {
      rebondir(b);
    }

    // Dessiner, puis envoyer seulement les lignes qui ont changé.
    int bas = max(haut, (int)b.y - r) + 2 * r;
    haut = min(haut, (int)b.y - r);
    if (haut < yScore + hScore && bas >= yScore) {
      ecrireScores(scores);  // la balle a pu passer dessus
    }
    for (int j = 0; j < 2; j++) {
      ecran.rect(raquettes[j], lignes[j], largeur, epaisseur, COULEURS[j], true);
    }
    ecran.circle((int)b.x, (int)b.y, r, STEAMI_WHITE, true);
    ecran.showRows(haut, bas - haut + 1);
    ecran.showRows(lignes[JAUNE], epaisseur);
    ecran.showRows(lignes[VERT], epaisseur);
    if (distance > rayon + r) {  // manquée, la balle est sortie de l'écran
      return b.vy > 0 ? JAUNE : VERT;
    }
    if (renvoyee) {
      tone(SPEAKER, 880, 30);
    }
    delay(5);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  mesurer();
  choisirModules();
  randomSeed(micros());  // le moment du geste : jamais deux fois la même partie
}

// Une partie
void loop() {
  int scores[2] = {0, 0};
  int perdant = JAUNE;
  while (scores[JAUNE] < GAGNE && scores[VERT] < GAGNE) {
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
