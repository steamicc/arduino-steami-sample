// Petit projet : une tortue qui dessine.
//
// Une tortue avance et tourne en laissant un trait derrière elle, comme dans le
// langage Logo. Quatre ordres suffisent : aller(), avancer(), tourner() et
// couleur(). A passe au dessin suivant : un carré, une étoile, une spirale, une
// rosace.
//
// La structure Tortue garde la position et la direction : chaque ordre part de
// là où le précédent s'est arrêté.
//
// Pour aller plus loin : écrire une fonction maison(), sur le modèle de
// carre(), et l'ajouter à la liste DESSINS.
//
// Matériel : l'écran et le bouton A de la carte. Aucun montage, toutes les
// révisions.

#include <SteamiScreen.h>
#include <SteamiButtons.h>

SteamiScreen ecran;
SteamiButtons boutons;

struct Tortue {
  float x = 0;
  float y = 0;
  int angle = 0;  // degrés, 0 vers la droite
  SteamiRgb trait = STEAMI_WHITE;

  // Se placer sans dessiner, en centièmes de l'écran : (50, 50) est au centre.
  void aller(int versX, int versY) {
    x = versX * ecran.width() / 100.0f;
    y = versY * ecran.height() / 100.0f;
  }

  // Longueur en centièmes de la largeur de l'écran.
  void avancer(int longueur) {
    float pas = longueur * ecran.width() / 100.0f;
    float departX = x;
    float departY = y;
    x += pas * cos(radians(angle));
    y += pas * sin(radians(angle));
    ecran.line(departX, departY, x, y, trait);
    ecran.show();
  }

  // Vers la droite ; un nombre négatif tourne vers la gauche.
  void tourner(int degres) {
    angle += degres;
  }

  void couleur(SteamiRgb nouvelle) {
    trait = nouvelle;
  }
};

// Un dessin : son nom, et la fonction qui donne les ordres à la tortue
struct Dessin {
  const char *nom;
  void (*tracer)(Tortue &tortue);
};

int numero = 0;  // le dessin affiché

// Avec &, chaque dessin conduit la tortue elle-même, et non une copie.
void carre(Tortue &tortue) {
  tortue.aller(30, 28);
  for (int i = 0; i < 4; i++) {
    tortue.avancer(40);
    tortue.tourner(90);
  }
}

void etoile(Tortue &tortue) {
  tortue.couleur(STEAMI_YELLOW);
  tortue.aller(22, 40);
  for (int i = 0; i < 5; i++) {
    tortue.avancer(56);
    tortue.tourner(144);
  }
}

void spirale(Tortue &tortue) {
  tortue.couleur(STEAMI_GREEN);
  for (int i = 0; i < 48; i++) {
    tortue.avancer(i);
    tortue.tourner(91);
  }
}

void rosace(Tortue &tortue) {
  for (int i = 0; i < 12; i++) {
    tortue.couleur(i % 2 == 1 ? STEAMI_RED : STEAMI_BLUE);
    for (int j = 0; j < 4; j++) {
      tortue.avancer(22);
      tortue.tourner(90);
    }
    tortue.tourner(30);
  }
}

const Dessin DESSINS[] = {
  {"Carré", carre},
  {"Étoile", etoile},
  {"Spirale", spirale},
  {"Rosace", rosace},
};
const int NOMBRE_DESSINS = sizeof(DESSINS) / sizeof(DESSINS[0]);

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
}

// Un tour de loop() : un dessin, puis l'attente du bouton A.
void loop() {
  Dessin dessin = DESSINS[numero];
  Serial.println(dessin.nom);
  ecran.clear();
  Tortue tortue;  // une nouvelle tortue, tournée vers la droite, au trait blanc
  tortue.aller(50, 50);
  dessin.tracer(tortue);
  ecran.subtitle(dessin.nom);
  ecran.show();
  while (!boutons.wasPressed(SteamiButton::A)) {
    delay(50);
  }
  numero = (numero + 1) % NOMBRE_DESSINS;
}
