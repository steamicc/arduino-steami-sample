// Petit projet : solide, liquide, gaz.
//
// Vingt particules réagissent à la température mesurée par la carte. Froide, la
// matière est solide : elles vibrent sur place, bien rangées. Au-dessus de
// FUSION, elle fond : elles glissent les unes sur les autres, au fond du
// récipient. Au-dessus d'EBULLITION, elle devient un gaz : elles occupent toute
// la place.
//
// Cette matière imaginaire fond à 26 °C et bout à 30 °C : souffler sur la
// carte, ou la tenir entre ses mains, suffit pour la changer d'état.
//
// Ce n'est qu'un modèle : les vraies particules sont bien plus nombreuses, et
// leur nombre ne change pas non plus quand la matière change d'état.
//
// Pour aller plus loin : choisir d'autres températures de fusion et
// d'ébullition, ou compter les chocs des particules contre le bord.
//
// Matériel : le capteur de température et l'écran de la carte. Aucun montage,
// toutes les révisions.

#include <SteamiScreen.h>
#include <SteamiTemperature.h>

SteamiScreen ecran;
SteamiTemperature thermometre;

const float FUSION = 26;      // °C
const float EBULLITION = 30;  // °C
const int NOMBRE = 20;

enum Matiere { INCONNUE, SOLIDE, LIQUIDE, GAZ };
const char *const NOMS[] = {"", "Solide", "Liquide", "Gaz"};
const SteamiRgb COULEURS[] = {STEAMI_GRAY, STEAMI_BLUE, STEAMI_WHITE, STEAMI_RED};

struct Particule {
  int x, y;
  int placeX, placeY;      // sa place dans le solide
  int vitesseX, vitesseY;  // dans le gaz, en pixels par image
};

Particule particules[NOMBRE];
Matiere avant = INCONNUE;  // l'état de l'image précédente

int demi;    // le récipient est un carré de côté 2 x demi
int taille;  // rayon d'une particule
int gauche, droite, haut, bas;

void mesurerRecipient() {
  demi = 54 * ecran.radius() / 100;
  taille = ecran.radius() / 14;
  gauche = ecran.centerX() - demi + taille;
  droite = ecran.centerX() + demi - taille;
  haut = ecran.centerY() - demi + taille;
  bas = ecran.centerY() + demi - taille;
}

// Dans le solide : quatre rangées de cinq, au fond.
void ranger() {
  for (int i = 0; i < NOMBRE; i++) {
    Particule &p = particules[i];
    p.placeX = ecran.centerX() + (i % 5 - 2) * 3 * taille;
    p.placeY = bas - (i / 5) * 3 * taille;
    p.x = p.placeX;
    p.y = p.placeY;
  }
}

// Au hasard, mais jamais nulle : la particule resterait immobile dans le gaz.
void tirerVitesses() {
  for (int i = 0; i < NOMBRE; i++) {
    Particule &p = particules[i];
    do {
      p.vitesseX = random(-6, 7);
      p.vitesseY = random(-6, 7);
    } while (p.vitesseX == 0 && p.vitesseY == 0);
  }
}

// Le tiers, arrondi vers le bas même pour un nombre négatif : -1 donne -1.
int tiers(int n) {
  return n < 0 ? (n - 2) / 3 : n / 3;
}

// Solide : chacune reste autour de sa place, et tremble plus fort en chauffant.
void vibrer(Particule &p, int force) {
  p.x += tiers(p.placeX - p.x) + random(-force, force + 1);
  p.y += tiers(p.placeY - p.y) + random(-force, force + 1);
}

// Liquide : elles se déplacent au hasard, sans dépasser la surface.
void couler(Particule &p) {
  int surface = ecran.centerY() + demi / 6;
  p.x += random(-taille, taille + 1);
  p.y += random(-taille, taille + 1);
  p.y = max(p.y, surface);
}

// Gaz : elles filent tout droit et rebondissent sur les parois.
void voler(Particule &p) {
  p.x += p.vitesseX;
  p.y += p.vitesseY;
  if (p.x < gauche || p.x > droite) {
    p.vitesseX = -p.vitesseX;
  }
  if (p.y < haut || p.y > bas) {
    p.vitesseY = -p.vitesseY;
  }
}

Matiere choisirEtat(float temperature) {
  if (temperature < FUSION) {
    return SOLIDE;
  }
  if (temperature < EBULLITION) {
    return LIQUIDE;
  }
  return GAZ;
}

void deplacer(Particule &p, Matiere etat, float temperature) {
  if (etat == SOLIDE) {
    vibrer(p, temperature < FUSION - 10 ? 1 : 2);
  } else if (etat == LIQUIDE) {
    couler(p);
  } else {
    voler(p);
  }
  p.x = min(max(p.x, gauche), droite);
  p.y = min(max(p.y, haut), bas);
}

// Écrit dans texte la température avec un chiffre après la virgule : « 21.5 ».
void ecrireNombre(char *texte, size_t place, float temperature) {
  int dixiemes = lrintf(temperature * 10);
  const char *signe = dixiemes < 0 ? "-" : "";
  snprintf(texte, place, "%s%d.%d", signe, abs(dixiemes) / 10, abs(dixiemes) % 10);
}

void annoncer(Matiere etat, float temperature) {
  char nombre[16];
  ecrireNombre(nombre, sizeof(nombre), temperature);
  Serial.print(NOMS[etat]);
  Serial.print(" à ");
  Serial.print(nombre);
  Serial.println(" °C");
}

void ecrireLegende(Matiere etat, float temperature) {
  char nombre[16];
  char texte[20];
  ecrireNombre(nombre, sizeof(nombre), temperature);
  snprintf(texte, sizeof(texte), "%s C", nombre);
  ecran.title(NOMS[etat]);
  ecran.subtitle(texte);
}

void afficherPanne() {
  Serial.println("Le capteur ne répond pas");
  ecran.clear();
  ecran.text("Pas de mesure");
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  thermometre.begin();
  mesurerRecipient();
  ranger();
}

void loop() {
  float temperature = thermometre.read();
  if (isnan(temperature)) {
    afficherPanne();
    delay(500);
    return;
  }
  if (avant == INCONNUE) {
    // La première mesure change un peu à chaque démarrage : le hasard aussi
    randomSeed(micros() + lrintf(temperature * 100));
    tirerVitesses();
  }
  Matiere etat = choisirEtat(temperature);
  if (etat != avant) {
    avant = etat;
    annoncer(etat, temperature);
  }

  ecran.clear();
  ecran.rect(ecran.centerX() - demi, ecran.centerY() - demi, 2 * demi, 2 * demi, STEAMI_GRAY);
  for (int i = 0; i < NOMBRE; i++) {
    deplacer(particules[i], etat, temperature);
    ecran.circle(particules[i].x, particules[i].y, taille, COULEURS[etat], true);
  }
  ecrireLegende(etat, temperature);
  ecran.show();
  delay(30);
}
