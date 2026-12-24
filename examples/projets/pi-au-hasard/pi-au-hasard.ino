// Petit projet : trouver pi au hasard.
//
// Lance des points au hasard dans un carré. Certains tombent dans le disque
// dessiné à l'intérieur, les autres dans les coins. La part de points dans le
// disque est égale au rapport des surfaces, pi / 4 : la multiplier par 4 donne
// donc une valeur de pi.
//
// Le résultat s'approche lentement de 3,1416 : pour une décimale de plus, il
// faut environ cent fois plus de points. Calculer ainsi, avec le hasard,
// s'appelle la méthode de Monte-Carlo.
//
// Pour aller plus loin : comparer le résultat de plusieurs cartes, puis faire
// la moyenne de la classe.
//
// Matériel : l'écran de la carte, et son gyroscope pour que le hasard change à
// chaque départ. Aucun montage, toutes les révisions.

#include <SteamiScreen.h>
#include <SteamiGyroscope.h>

const int PAR_IMAGE = 40;
const int TOTAL = 20000;

SteamiScreen ecran;
SteamiGyroscope gyroscope;

int points = 0;
int dedans = 0;

// Demi-côté du carré, et rayon du disque.
int demiCote() {
  return 55 * ecran.radius() / 100;
}

// Sans cela, chaque départ donnerait les mêmes points. Même posée, la carte ne
// mesure jamais tout à fait la même rotation : ce bruit choisit le départ.
void melangerLeHasard() {
  unsigned long graine = micros();
  if (gyroscope.begin()) {
    for (int i = 0; i < 8; i++) {
      SteamiVector rotation = gyroscope.read();
      if (!isnan(rotation.x)) {
        graine = graine * 31 + (long)(rotation.x * 1000);
        graine = graine * 31 + (long)(rotation.y * 1000);
        graine = graine * 31 + (long)(rotation.z * 1000);
      }
      delay(10);
    }
  }
  randomSeed(graine);
}

// Un nombre au hasard entre -1 et 1.
float auHasard() {
  return 2 * (random(32768) / 32768.0f) - 1;
}

void lancerUnPoint() {
  float x = auHasard();
  float y = auHasard();
  SteamiRgb couleur = STEAMI_BLUE;
  points++;
  if (x * x + y * y <= 1) {
    dedans++;
    couleur = STEAMI_YELLOW;
  }
  int demi = demiCote();
  ecran.pixel(ecran.centerX() + x * demi, ecran.centerY() + y * demi, couleur);
}

void afficherResultat() {
  // pi en dix-millièmes, arrondi au plus proche : 31416 s'écrit 3.1416
  long valeur = (40000L * dedans + points / 2) / points;
  char pi[20];
  char compte[20];
  snprintf(pi, sizeof(pi), "pi = %ld.%04ld", valeur / 10000, valeur % 10000);
  snprintf(compte, sizeof(compte), "%d points", points);

  // Effacer seulement les deux textes : le dessin reste
  int demi = demiCote();
  int cy = ecran.centerY();
  ecran.rect(0, 0, ecran.width(), cy - demi, STEAMI_BLACK, true);
  ecran.rect(0, cy + demi, ecran.width(), ecran.height(), STEAMI_BLACK, true);
  ecran.title(pi);
  ecran.subtitle(compte);
  ecran.show();
  if (points % 1000 == 0) {
    Serial.print("pi: ");
    Serial.println(valeur / 10000.0f, 4);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  melangerLeHasard();
  int demi = demiCote();
  int cx = ecran.centerX();
  int cy = ecran.centerY();
  ecran.clear();
  ecran.rect(cx - demi, cy - demi, 2 * demi, 2 * demi, STEAMI_GRAY);
  ecran.circle(cx, cy, demi, STEAMI_GRAY);
}

void loop() {
  if (points >= TOTAL) {
    delay(100);  // terminé : le résultat reste affiché
    return;
  }
  for (int i = 0; i < PAR_IMAGE; i++) {
    lancerUnPoint();
  }
  afficherResultat();
}
