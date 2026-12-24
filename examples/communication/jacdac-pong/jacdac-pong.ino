// Pong Jacdac : un Pong à un joueur sur tout l'écran rond, avec le curseur
// comme manette. Il déplace la raquette en bas du terrain. La balle rebondit
// sur le bord du disque ; chaque renvoi rapporte un point et accélère la balle.
// L'endroit où elle touche la raquette choisit sa direction : au milieu elle
// repart droit, près d'un bout elle part de côté. Une balle manquée coûte une
// vie : les vies restantes sont les LED rouges de l'anneau. Après la troisième,
// un appui sur le bouton carré relance une partie.
//
// Pour aller vite, le croquis n'envoie à l'écran (showRows) que les lignes où
// quelque chose bouge. La vitesse de la balle se compte en pixels par seconde :
// elle ne dépend pas du nombre d'images.
//
// Matériel : les modules Slider, RGB Ring et Keycap Button du kit Jacdac A de
// KittenBot, branchés sur le connecteur Jacdac de la carte.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacSlider curseur;
JacdacRgbRing anneau;
JacdacKeycapButton bouton;

const int NB_LED = 8;  // LED de l'anneau du kit A
const int VIES = 3;

// Les dimensions du jeu suivent la taille de l'écran : mesurer() les calcule.
int centre;
int rayon;      // le terrain : tout le disque
int r;          // rayon de la balle
int limite;     // la balle rebondit quand elle est à cette distance du centre
int largeur;    // la raquette
int epaisseur;
int ligne;      // le haut de la raquette
int demi;       // du centre au bord du disque, à la hauteur de la raquette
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
  ligne = centre + rayon * 7 / 10;
  float bas = ligne + epaisseur - centre;
  demi = (int)sqrtf(rayon * rayon - bas * bas) - 2;
  yScore = centre / 4;
  hScore = ecran.textHeight();
  vitesseDepart = taille * 0.6f;
}

void montrerVies(int vies) {
  for (int i = 0; i < NB_LED; i++) {
    anneau.setPixel(i, i < vies ? 255 : 0, 0, 0);
  }
  anneau.show();
}

int lireRaquette(int avant) {
  float position = curseur.position();
  if (isnan(position)) {  // le curseur est débranché : la raquette attend
    return avant;
  }
  return centre - demi + (int)(position * (2 * demi - largeur) / 100);
}

void ecrireScore(int score) {
  char texte[12];
  snprintf(texte, sizeof(texte), "%d", score);
  int l = ecran.textWidth(texte);
  ecran.rect(centre - l, yScore, 2 * l, hScore, STEAMI_BLACK, true);
  ecran.text(texte, centre - l / 2, yScore, STEAMI_WHITE);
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
  if (fabsf(b.vy) < vitesse / 4) {  // presque à plat, elle ne reviendrait pas vers la raquette
    b.vy = b.vy > 0 ? vitesse / 4 : -vitesse / 4;
  }
  b.x = centre + nx * limite;
  b.y = centre + ny * limite;
}

// Joue une balle jusqu'à ce qu'elle soit manquée, et rend le score.
int jouerBalle(int score) {
  ecran.clear();
  ecran.circle(centre, centre, rayon, STEAMI_DARK);
  ecrireScore(score);
  ecran.show();
  int raquette = centre - largeur / 2;
  float vitesse = vitesseDepart;
  // La balle part du haut, d'un côté ou de l'autre.
  Balle b;
  b.x = centre;
  b.y = centre - rayon / 2;
  b.vx = vitesse * (random(2) == 0 ? -0.5f : 0.5f);
  b.vy = vitesse * 0.85f;
  bool manquee = false;
  unsigned long avant = millis();

  while (true) {
    // Effacer ce qui va bouger.
    int haut = (int)b.y - r;
    ecran.circle((int)b.x, (int)b.y, r, STEAMI_BLACK, true);
    ecran.rect(raquette, ligne, largeur, epaisseur, STEAMI_BLACK, true);

    // Avancer du temps écoulé, en secondes.
    unsigned long maintenant = millis();
    float duree = min(maintenant - avant, 100UL) / 1000.0f;
    avant = maintenant;
    raquette = lireRaquette(raquette);
    b.x += b.vx * duree;
    b.y += b.vy * duree;
    bool renvoyee = false;
    if (!manquee && b.vy > 0 && b.y + r >= ligne) {
      float ecart = b.x - (raquette + largeur / 2.0f);  // du milieu de la raquette à la balle
      if (fabsf(ecart) <= largeur / 2.0f + r) {
        b.y = ligne - r - 1;
        vitesse = min(vitesse * 1.08f, 3 * vitesseDepart);  // la balle accélère
        float angle = 2 * ecart / largeur;
        b.vx = vitesse * sinf(angle);
        b.vy = -vitesse * cosf(angle);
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
    if (renvoyee) {
      score++;
    }
    int bas = max(haut, (int)b.y - r) + 2 * r;
    haut = min(haut, (int)b.y - r);
    if (renvoyee || (haut < yScore + hScore && bas >= yScore)) {
      ecrireScore(score);
      ecran.showRows(yScore, hScore);
    }
    ecran.rect(raquette, ligne, largeur, epaisseur, STEAMI_YELLOW, true);
    ecran.circle((int)b.x, (int)b.y, r, STEAMI_WHITE, true);
    ecran.showRows(haut, bas - haut + 1);
    ecran.showRows(ligne, epaisseur);
    if (distance > rayon + r) {  // manquée, la balle est sortie de l'écran
      return score;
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
  mesurer();
}

// Une partie
void loop() {
  randomSeed(micros());
  int score = 0;
  for (int vies = VIES; vies > 0; vies--) {
    montrerVies(vies);
    score = jouerBalle(score);
    tone(SPEAKER, 150, 400);
    delay(1200);
  }
  montrerVies(0);
  ecran.clear();
  ecran.value(score, nullptr, SteamiAt::CENTER, "Perdu ! Score");
  ecran.subtitle("Bouton : rejouer");
  ecran.show();
  bouton.wasPressed();  // oublier un appui fait pendant la partie
  while (!bouton.wasPressed()) {
    delay(50);
  }
}
