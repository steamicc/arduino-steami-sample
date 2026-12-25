// Bras qui apprend un geste Jacdac. Un bras à deux servomoteurs que l'on conduit
// à la main : le curseur commande le premier, le bouton rotatif le second. Le
// bouton carré change de mode, dans cet ordre :
//
// 1. LIBRE (anneau bleu) : conduire le bras ;
// 2. APPREND (anneau rouge) : le croquis retient les mouvements, pendant
//    10 secondes au plus ;
// 3. REJOUE (anneau vert) : le bras refait le geste en boucle, tout seul.
//
// C'est ainsi que l'on programme certains robots d'usine : en leur montrant le
// geste.
//
// Matériel : les modules Slider, Rotary Button, Keycap Button et RGB Ring du
// kit Jacdac A de KittenBot, le module Servo du kit B avec deux servomoteurs,
// sur les sorties 1 et 2, et un bras en carton. En passant en mode LIBRE, le
// bras rejoint d'un coup la position des commandes : éloigner les doigts.
//
// Alimentation : brancher aussi le module Power du kit B, avec son chargeur.
// Le connecteur de la carte ne fournit pas assez de courant pour deux servomoteurs.
//
// Pas encore essayé avec les vrais modules.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacSlider curseur;
JacdacRotaryButton molette;
JacdacKeycapButton bouton;
JacdacRgbRing anneau;
JacdacServo servo1(0, 1);  // premier module Servo, sortie 1
JacdacServo servo2(0, 2);  // le même module, sortie 2

const unsigned long PERIODE_MS = 100;  // une position toutes les 100 ms
const int N = 100;  // positions retenues au plus : 10 secondes
const int DEGRES_PAR_CRAN = 9;

const int LIBRE = 0;
const int APPREND = 1;
const int REJOUE = 2;
const char* const NOMS[3] = {"LIBRE", "APPREND", "REJOUE"};

uint8_t geste1[N];  // les angles retenus, de 0 à 180
uint8_t geste2[N];
int nombre = 0;  // positions retenues
int angle1 = 90;
int angle2 = 90;
float cranAvant = NAN;

int mode = LIBRE;
int rang = 0;  // la position à retenir ou à rejouer
unsigned int tour = 0;
int montre = -1;  // ce que l'écran montre
unsigned long prochain;  // l'heure du prochain tour

void afficher() {
  char angles[32];
  snprintf(angles, sizeof(angles), "%d et %d degrés", angle1, angle2);
  ecran.clear();
  ecran.title("BRAS");
  ecran.text(NOMS[mode], SteamiAt::CENTER, STEAMI_WHITE, 2);
  ecran.subtitle(angles, "Bouton : suite", STEAMI_LIGHT);
  ecran.show();
}

// Bleu en mode LIBRE, rouge en APPREND, vert en REJOUE
void colorer() {
  if (mode == LIBRE) {
    anneau.fill(0, 0, 255);
  } else if (mode == APPREND) {
    anneau.fill(255, 0, 0);
  } else {
    anneau.fill(0, 255, 0);
  }
}

// Met à jour les deux angles ; une commande débranchée garde le sien.
void lireCommandes() {
  float position = curseur.position();
  if (!isnan(position)) {
    angle1 = position * 180 / 100;
  }
  float cran = molette.position();
  if (!isnan(cran) && !isnan(cranAvant)) {
    angle2 += (int)(cran - cranAvant) * DEGRES_PAR_CRAN;
    angle2 = constrain(angle2, 0, 180);
  }
  cranAvant = cran;
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  prochain = millis();
}

// Une position du bras
void loop() {
  if (bouton.wasPressed() || (mode == APPREND && rang == N)) {
    if (mode == APPREND) {
      nombre = rang;
    }
    mode = (mode + 1) % 3;
    if (mode == REJOUE && nombre == 0) {  // rien n'a été retenu
      mode = LIBRE;
    }
    rang = 0;
    montre = -1;
    tone(SPEAKER, 660 + 220 * mode, 80);
  }
  if (mode == REJOUE) {
    angle1 = geste1[rang];
    angle2 = geste2[rang];
    rang = (rang + 1) % nombre;
  } else {
    lireCommandes();
    if (mode == APPREND) {
      geste1[rang] = angle1;
      geste2[rang] = angle2;
      rang++;
    }
  }
  servo1.setAngle(angle1);
  servo2.setAngle(angle2);
  // Refaire l'écran deux fois par seconde au plus, pour un bras régulier.
  tour++;
  int angles = angle1 * 181 + angle2;
  if (montre == -1 || (tour % 5 == 0 && montre != angles)) {
    montre = angles;
    colorer();
    afficher();
  }
  // Un horaire fixe : un tour trop long est rattrapé par les suivants.
  prochain += PERIODE_MS;
  long attente = (long)(prochain - millis());
  if (attente > 0) {
    delay(attente);
  } else if (attente < -(long)PERIODE_MS) {  // trop de retard
    prochain = millis();
  }
}
