// Dino Steam : une course sans fin façon « Dino Run ». Le personnage STeaMi
// saute par-dessus des cactus qui arrivent de plus en plus vite : A fait un
// petit saut, B un grand saut. Chaque cactus passé donne un point. MENU
// démarre la partie, la met en pause et la relance après le game over.
//
// Portage Arduino du programme MicroPython game/dinoSteam de
// steamicc/micropython-steami-sample (main.py et pins.py).
// Différences avec l'original :
// - « Pause » s'affiche dès l'appui sur MENU, et la partie reprend à l'appui
//   suivant (l'original attendait le relâchement du bouton) ;
// - un appui sur MENU fait pour démarrer ne met plus aussitôt le jeu en pause ;
// - un appui bref sur A ou B entre deux images n'est pas perdu.
// La collision reste celle de l'original (seuil y > 70) : le personnage
// perd déjà quand son pied passe jusqu'à 3 unités au-dessus du cactus.
//
// Le jeu calcule en unités de 128 px ; u() les convertit en pixels réels.
// Un pixel de sprite fait k pixels de côté : 1 sur l'écran de 128 px
// (V1a/V1b), 2 sur l'écran rond de 240 px (V1c).

#include <SteamiScreen.h>
#include <SteamiButtons.h>

SteamiScreen ecran;
SteamiButtons boutons;

// Bitmaps : une ligne par octet, le bit de poids fort à gauche
const uint8_t STEAMI_BITMAP[] = {
  0b00111100,
  0b01111110,
  0b11111111,
  0b11011101,
  0b10101010,
  0b11111111,
  0b11111111,
  0b01111110,
  0b00111100,
  0b01111110,
  0b11111111,
};
const int STEAMI_LIGNES = sizeof(STEAMI_BITMAP);

const uint8_t CACTUS_BITMAP[] = {
  0b00100000,
  0b00101000,
  0b10111000,
  0b11100000,
  0b00100000,
  0b00100000,
};
const int CACTUS_LIGNES = sizeof(CACTUS_BITMAP);

// Constantes
const int GROUND_Y = 78;
const int STEAMI_X = 20;
const float JUMP_SMALL = -5;
const float JUMP_BIG = -6;

// Limites de la difficulté
const float MAX_CACTUS_SPEED = 6.0;
const float SPEED_INCREMENT = 0.15;
const float MAX_GRAVITY = 1.5;
const float MIN_POS = -10;

int pix = 1;                            // côté d'un pixel de sprite (k)
int groundPx = 0;                       // ligne du sol, en pixels réels

// Convertit une longueur en unités de 128 px en pixels réels (tronqué vers 0)
int u(float v) {
  return (int)(v * ecran.width() / 128);
}

// Fonctions d'affichage
void drawBitmap(const uint8_t* bitmap, int lignes, int x, int y, SteamiRgb couleur) {
  // chaque bit à 1 devient un carré de pix x pix pixels
  for (int row = 0; row < lignes; row++) {
    for (int col = 0; col < 8; col++) {
      if (bitmap[row] & (0x80 >> col)) {
        ecran.rect(x + col * pix, y + row * pix, pix, pix, couleur, true);
      }
    }
  }
}

void drawBackground() {
  ecran.clear();
  ecran.rect(0, groundPx, ecran.width(), pix, STEAMI_WHITE, true);
}

void drawSteami(int x, int y) {
  // x, y en unités de 128 px ; le bas du sprite garde sa hauteur au-dessus du sol
  int py = groundPx - u(90 - STEAMI_LIGNES - y) - STEAMI_LIGNES * pix;
  drawBitmap(STEAMI_BITMAP, STEAMI_LIGNES, u(x), py, STEAMI_WHITE);
}

void drawCactus(float x) {
  // x en unités de 128 px, avec ses décimales
  drawBitmap(CACTUS_BITMAP, CACTUS_LIGNES, u(x), groundPx - CACTUS_LIGNES * pix, STEAMI_GREEN);
}

// Attendre un appui sur MENU (un appui fait avant ne compte pas)
void waitForMenu() {
  while (boutons.waitForPress() != SteamiButton::MENU) {
  }
}

void menuScreen() {
  ecran.clear();
  ecran.text("Dino Steam", SteamiAt::CENTER, STEAMI_WHITE);
  ecran.subtitle("Menu to start", "A/B to jump", STEAMI_DARK);
  ecran.show();
  waitForMenu();
}

// Un bouton compte s'il est tenu, ou s'il a été appuyé depuis l'image d'avant
bool appui(SteamiButton bouton) {
  bool vu = boutons.wasPressed(bouton);
  return vu || boutons.isPressed(bouton);
}

// Une partie : rend le score quand le personnage touche un cactus
int gameScreen() {
  float posCactus = 120.0;              // float pour une vitesse décimale
  float ySteami = GROUND_Y;
  float yVelocity = 0.0;
  int points = 0;

  // Variables dynamiques
  float cactusSpeed = 1.0;              // unités par image
  float gravity = 0.5;

  char texte[12];

  while (true) {
    drawBackground();

    // Déplacement du cactus
    posCactus -= cactusSpeed;
    if (posCactus < MIN_POS) {
      posCactus = 128.0;
      points++;

      // Accélération progressive
      cactusSpeed = min(cactusSpeed + SPEED_INCREMENT, MAX_CACTUS_SPEED);
      gravity = min(gravity + 0.02f, MAX_GRAVITY);
    }

    drawCactus(posCactus);

    // Gestion du saut
    bool sautA = appui(SteamiButton::A);
    bool sautB = appui(SteamiButton::B);
    if (sautA && ySteami == GROUND_Y) {
      yVelocity = JUMP_SMALL;
    }
    if (sautB && ySteami == GROUND_Y) {
      yVelocity = JUMP_BIG;
    }

    // Gravité
    ySteami += yVelocity;
    yVelocity += gravity;

    if (ySteami > GROUND_Y) {
      ySteami = GROUND_Y;
      yVelocity = 0.0;
    }

    drawSteami(STEAMI_X, (int)ySteami);

    // Afficher le score
    snprintf(texte, sizeof(texte), "%d", points);
    ecran.text(texte, SteamiAt::S, STEAMI_WHITE);

    // Collision
    int cactusX = (int)posCactus;
    if (STEAMI_X + 8 > cactusX && STEAMI_X < cactusX + 5 && ySteami > 70) {
      return points;                    // perdu : rend le score
    }

    // Pause
    if (boutons.wasPressed(SteamiButton::MENU)) {
      ecran.text("Pause", SteamiAt::N, STEAMI_WHITE);
      ecran.show();
      waitForMenu();
    }

    ecran.show();
    delay(20);                          // réduire cette valeur pour accélérer le jeu
  }
}

void gameOverScreen(int points) {
  char texte[20];
  ecran.clear();
  ecran.text("GAME OVER!", SteamiAt::N, STEAMI_WHITE);
  snprintf(texte, sizeof(texte), "Score: %d", points);
  ecran.text(texte, SteamiAt::CENTER, STEAMI_WHITE);
  // 15 caractères ne tiennent pas sur une ligne de l'écran rond de 240 px
  ecran.subtitle("Menu to", "restart", STEAMI_DARK);
  ecran.show();
  waitForMenu();
}

void setup() {
  Serial.begin(115200);
  // Écran : SSD1327 sur V1a/V1b, GC9A01 sur V1c. begin() le plus tôt
  // possible : la mémoire de l'image est réservée à ce moment.
  if (!ecran.begin()) {
    Serial.print("Erreur: ");
    Serial.println(ecran.error());
  }
  boutons.begin();

  pix = max(1, (ecran.width() + 64) / 128);
  groundPx = u(90);

  menuScreen();
}

void loop() {
  int score = gameScreen();
  gameOverScreen(score);
}
