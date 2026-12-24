// Vote de la classe Jacdac : un appui sur le bouton carré compte un oui, un
// appui sur le bouton rotatif compte un non. L'écran montre une colonne par
// réponse, et l'anneau de LED se partage entre le vert (oui) et le rouge (non).
// Approcher un aimant du capteur d'aimant remet les voix à zéro.
//
// Matériel : les modules Keycap Button, Rotary Button, Magnet Sensor et RGB Ring
// du kit Jacdac A de KittenBot, branchés sur le connecteur Jacdac de la carte.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacKeycapButton oui;
JacdacRotaryButton non;
JacdacMagnetSensor aimant;
JacdacRgbRing anneau;

const int NB_LED = 8;  // LED de l'anneau du kit A

int voixOui = 0;
int voixNon = 0;
bool changees = true;  // les voix ont changé : redessiner

// Une colonne et son nombre de voix
void colonne(int numero, int voix, int plus, SteamiRgb couleur, const char* nom) {
  int bas = ecran.height() * 2 / 3;  // le pied des colonnes, les voix s'écrivent dessous
  int largeur = ecran.width() / 6;
  int x = ecran.width() / 2 + (numero * 2 - 1) * largeur - largeur / 2;
  int hauteur = ecran.height() * 2 / 5 * voix / plus;
  ecran.rect(x, bas - hauteur, largeur, hauteur, couleur, true);
  char texte[16];
  snprintf(texte, sizeof(texte), "%s %d", nom, voix);
  int marge = (largeur - ecran.textWidth(texte)) / 2;
  ecran.text(texte, x + marge, bas + 4, STEAMI_WHITE);
}

void afficher() {
  ecran.clear();
  ecran.title("VOTE");
  int plus = max(max(voixOui, voixNon), 1);
  colonne(0, voixOui, plus, STEAMI_GREEN, "OUI");
  colonne(1, voixNon, plus, STEAMI_RED, "NON");
  ecran.subtitle("Aimant : remise à zéro", STEAMI_LIGHT);
  ecran.show();
}

// L'anneau se partage entre les oui et les non.
void partager() {
  int total = voixOui + voixNon;
  int verts = total > 0 ? lrintf((float)voixOui * NB_LED / total) : 0;  // au plus proche
  for (int i = 0; i < NB_LED; i++) {
    if (total == 0) {
      anneau.setPixel(i, 20, 20, 20);  // pas encore de vote
    } else if (i < verts) {
      anneau.setPixel(i, 0, 255, 0);
    } else {
      anneau.setPixel(i, 255, 0, 0);
    }
  }
  anneau.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  oui.getPresses();  // un appui avant le début ne compte pas
  non.getPresses();
}

void loop() {
  int appuis = oui.getPresses();  // les appuis depuis la dernière lecture
  if (appuis > 0) {
    voixOui += appuis;
    changees = true;
    tone(SPEAKER, 1200, 60);
  }
  appuis = non.getPresses();
  if (appuis > 0) {
    voixNon += appuis;
    changees = true;
    tone(SPEAKER, 400, 60);
  }
  if (aimant.wasDetected()) {
    if (voixOui + voixNon > 0) {
      changees = true;
    }
    voixOui = 0;
    voixNon = 0;
    tone(SPEAKER, 2000, 150);
  }
  if (changees) {
    changees = false;
    afficher();
    partager();
  }
  delay(50);
}
