// Lampe animée Jacdac : cinq animations sur l'anneau de LED, arc-en-ciel qui
// tourne, comète, respiration, feu de camp et gyrophare. Le bouton carré passe
// à l'animation suivante, le curseur règle la vitesse, et la main au-dessus du
// capteur de lumière règle la luminosité : plus la main cache le capteur, plus
// l'anneau baisse. L'écran affiche le nom de l'animation et la vitesse.
//
// Matériel : les modules RGB Ring, Keycap Button, Slider et Light Sensor du kit
// Jacdac A de KittenBot, branchés sur le connecteur Jacdac de la carte. Sans
// curseur, la vitesse reste moyenne ; sans capteur de lumière, la luminosité ne
// change pas.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacRgbRing anneau;
JacdacKeycapButton bouton;
JacdacSlider curseur;
JacdacLightSensor capteur;

const int NB_LED = 8;  // LED de l'anneau du kit A
const int NB_ANIMATIONS = 5;
const char* const NOMS[NB_ANIMATIONS] = {"Arc-en-ciel", "Comète", "Respiration",
                                         "Feu de camp", "Gyrophare"};
// Dessiner l'écran est lent et fige l'anneau : pas plus souvent
const unsigned long REDESSIN_MS = 300;

struct Couleur {
  int rouge, vert, bleu;  // de 0 à 255
};

int animation = 0;
int etape = 0;
int luminosite = -1;  // le dernier réglage de l'anneau, -1 avant le premier

// Ce que montre l'écran : on ne le redessine que s'il change.
int animationAffichee = -1;  // -1 : rien encore
int vitesseAffichee = -1;
unsigned long dessine = 0;  // l'heure du dernier dessin

// Couleur de l'arc-en-ciel : t fait un tour de 0 à 255, puis recommence.
Couleur roue(int t) {
  t = t % 256;
  if (t < 85) {
    return {255 - 3 * t, 3 * t, 0};
  }
  if (t < 170) {
    t -= 85;
    return {0, 255 - 3 * t, 3 * t};
  }
  t -= 170;
  return {3 * t, 0, 255 - 3 * t};
}

// La couleur de la LED i à cette étape de l'animation
Couleur couleurLed(int i) {
  if (animation == 0) {  // arc-en-ciel qui tourne
    return roue(i * 256 / NB_LED + etape * 8);
  }
  if (animation == 1) {  // comète : une tête blanche suivie d'une traîne bleue
    int ecart = (etape + NB_LED - i) % NB_LED;  // de la tête à cette LED
    if (ecart == 0) {
      return {255, 255, 255};
    }
    return {0, 0, 255 >> (2 * ecart)};  // quatre fois moins à chaque LED
  }
  if (animation == 2) {  // respiration : tout l'anneau monte et descend
    int niveau = (int)(127 + 127 * sin(etape / 6.0));
    return {0, niveau, niveau};
  }
  if (animation == 3) {  // feu de camp : un orange qui vacille
    int niveau = random(60, 256);
    return {niveau, niveau / 4, 0};
  }
  // Gyrophare : une moitié bleue, une moitié rouge, qui s'échangent
  bool premiereMoitie = i < NB_LED / 2;
  bool etapePaire = etape % 2 == 0;
  if (premiereMoitie == etapePaire) {
    return {0, 0, 255};
  }
  return {255, 0, 0};
}

// Prépare une étape de l'animation, LED par LED, puis l'envoie à l'anneau.
void animer() {
  for (int i = 0; i < NB_LED; i++) {
    Couleur c = couleurLed(i);
    anneau.setPixel(i, c.rouge, c.vert, c.bleu);
  }
  anneau.show();
}

void afficher(float vitesse) {
  int taille = ecran.width() > 128 ? 2 : 1;  // taille du texte
  ecran.clear();
  ecran.title("LAMPE");
  const char* nom = NOMS[animation];
  int x = (ecran.width() - ecran.textWidth(nom, taille)) / 2;
  int y = ecran.height() / 2 - ecran.textHeight(taille);
  ecran.text(nom, x, y, STEAMI_WHITE, taille);
  ecran.bar(vitesse, 100, STEAMI_LIGHT);
  ecran.subtitle("Bouton : animation", "Curseur : vitesse");
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
}

void loop() {
  if (bouton.wasPressed()) {
    animation = (animation + 1) % NB_ANIMATIONS;
    randomSeed(micros());  // l'instant de l'appui change le hasard du feu
  }
  float vitesse = curseur.position();  // 0 à 100 %, NAN sans curseur
  if (isnan(vitesse)) {
    vitesse = 50;
  }
  // Sans capteur, la lumière vaut NAN : la luminosité ne change pas.
  float lumiere = capteur.lightLevel();
  if (!isnan(lumiere) && (int)lumiere / 5 != luminosite) {
    luminosite = (int)lumiere / 5;
    anneau.setBrightness(3 + lumiere * 30 / 100);  // 3 à 33 %, jamais en plein
  }
  animer();
  etape++;

  int dizaine = (int)vitesse / 10;
  bool change = animation != animationAffichee || dizaine != vitesseAffichee;
  if (change && (animationAffichee < 0 || millis() - dessine >= REDESSIN_MS)) {
    animationAffichee = animation;
    vitesseAffichee = dizaine;
    afficher(vitesse);
    dessine = millis();
  }
  delay(200 - (int)vitesse * 19 / 10);  // 200 ms (lent) à 10 ms (rapide)
}
