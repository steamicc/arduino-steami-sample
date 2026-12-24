// Plug and play Jacdac : l'écran liste les six modules du kit A, en vert ceux
// qui sont branchés, en gris les autres, et se met à jour dès qu'on branche ou
// débranche un module, sans relancer le croquis. Avec deux modules du même
// type, il écrit « x2 » : un seul des deux sert, et l'autre prend sa place
// quand on le débranche. Chaque module branché ajoute son effet à l'anneau de
// LED :
//
// - le curseur choisit le nombre de LED allumées ;
// - le bouton rotatif change la couleur ;
// - le capteur de lumière règle la luminosité (la main au-dessus baisse
//   l'anneau) ;
// - l'aimant approché du capteur d'aimant rend l'anneau rouge ;
// - un appui sur le bouton carré fait un flash blanc.
//
// Commencer avec l'anneau seul, puis brancher les modules un par un pendant que
// le croquis tourne. Au démarrage, chaque module absent écrit une ligne J01
// dans le moniteur série : c'est normal.
//
// Matériel : les modules du kit Jacdac A de KittenBot (RGB Ring, Slider, Rotary
// Button, Light Sensor, Magnet Sensor, Keycap Button), branchés sur le
// connecteur Jacdac de la carte, dans n'importe quel ordre et à n'importe quel
// moment.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacRgbRing anneau;
JacdacSlider curseur;
JacdacRotaryButton molette;
JacdacLightSensor capteur;
JacdacMagnetSensor aimant;
JacdacKeycapButton bouton;

const int NB_LED = 8;  // LED de l'anneau du kit A

struct TypeModule {
  const char* nom;
  uint32_t service;
};

struct Couleur {
  int rouge, vert, bleu;  // de 0 à 255
};

// Chaque module annonce sur le bus les services qu'il rend, par leur numéro.
const uint32_t TOURNER = 0x10FA29C9;
const int NB_TYPES = 6;
const TypeModule MODULES[NB_TYPES] = {
  {"Anneau", 0x1609D4F0},
  {"Curseur", 0x1F274746},
  {"Bouton rotatif", TOURNER},
  {"Lumière", 0x17DC9A1C},
  {"Aimant", 0x12FE180F},
  {"Bouton carré", 0x1473A263},
};

// Les nombres que montre l'écran, -1 : rien encore
int affiches[NB_TYPES] = {-1, -1, -1, -1, -1, -1};
int luminosite = -1;  // le dernier réglage de l'anneau, -1 avant le premier
int flash = 0;        // les tours de boucle qui restent au flash blanc

// Couleur de l'arc-en-ciel : t fait un tour de 0 à 255, puis recommence.
Couleur roue(int t) {
  t = (t % 256 + 256) % 256;  // de 0 à 255, même si t est négatif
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

// Le nombre de modules branchés d'un type
int compter(uint32_t service) {
  int nombre = 0;
  for (size_t i = 0; i < Jacdac.deviceCount(); i++) {
    bool rendService = Jacdac.device(i).index(service) >= 0;
    bool tourne = Jacdac.device(i).index(TOURNER) >= 0;
    // Le bouton rotatif a aussi le service du bouton carré : ne le compter
    // qu'une fois.
    if (rendService && (service == TOURNER || !tourne)) {
      nombre++;
    }
  }
  return nombre;
}

// Écrit la liste des modules, avec les nombres du tableau affiches.
void afficher() {
  ecran.clear();
  ecran.title("MODULES");
  int hauteur = ecran.textHeight() + 4;
  int y = (ecran.height() - NB_TYPES * hauteur) / 2;
  for (int i = 0; i < NB_TYPES; i++) {
    char texte[32];
    if (affiches[i] > 1) {
      snprintf(texte, sizeof(texte), "%s x%d", MODULES[i].nom, affiches[i]);
    } else {
      snprintf(texte, sizeof(texte), "%s", MODULES[i].nom);
    }
    int x = (ecran.width() - ecran.textWidth(texte)) / 2;
    ecran.text(texte, x, y, affiches[i] > 0 ? STEAMI_GREEN : STEAMI_DARK);
    y += hauteur;
  }
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  Jacdac.start();  // écouter le bus avant de compter les modules
}

void loop() {
  bool change = false;  // un module vient d'être branché ou débranché
  for (int i = 0; i < NB_TYPES; i++) {
    int nombre = compter(MODULES[i].service);
    if (nombre != affiches[i]) {
      affiches[i] = nombre;
      change = true;
    }
  }
  if (change) {
    afficher();
  }

  // Un module absent donne NAN : son effet ne s'applique pas.
  int allumees = NB_LED;
  float position = curseur.position();
  if (!isnan(position)) {
    allumees = lrintf(position * NB_LED / 100);  // au plus proche
  }
  Couleur couleur = {0, 0, 255};
  float crans = molette.position();
  if (!isnan(crans)) {
    couleur = roue((int)(crans * 256 / 20));  // un tour : tout l'arc-en-ciel
  }
  float lumiere = capteur.lightLevel();
  if (!isnan(lumiere) && (int)lumiere / 5 != luminosite) {
    luminosite = (int)lumiere / 5;
    anneau.setBrightness(3 + lumiere * 30 / 100);  // 3 à 33 %
  }
  if (aimant.isDetected()) {
    couleur = {255, 0, 0};
  }
  if (bouton.wasPressed()) {
    flash = 4;  // le flash dure 4 tours de boucle, 200 ms
  }
  if (flash > 0) {
    flash--;
    couleur = {255, 255, 255};
    allumees = NB_LED;
  }

  for (int i = 0; i < NB_LED; i++) {
    if (i < allumees) {
      anneau.setPixel(i, couleur.rouge, couleur.vert, couleur.bleu);
    } else {
      anneau.setPixel(i, 0, 0, 0);
    }
  }
  anneau.show();
  delay(50);
}
