// Chasse au trésor Jacdac : un joueur cache un aimant sous l'un de plusieurs
// gobelets retournés, pendant que l'autre ne regarde pas. Le chercheur promène
// le capteur d'aimant au-dessus des gobelets, au bout de son câble, comme une
// sonde. Plus l'aimant est proche, plus l'anneau de LED se remplit (du vert au
// rouge), plus la jauge de l'écran monte et plus les bips se rapprochent.
// À partir de 80 %, le trésor est trouvé. Éloigner alors la sonde de l'aimant,
// puis appuyer sur le bouton carré pour relancer une chasse.
//
// Matériel : les modules Magnet Sensor, RGB Ring et Keycap Button du kit
// Jacdac A de KittenBot, branchés sur le connecteur Jacdac de la carte, un
// aimant et quelques gobelets opaques. Le capteur ignore les champs faibles :
// sa force vaut 0 en dessous d'environ 12 %.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacMagnetSensor sonde;
JacdacRgbRing anneau;
JacdacKeycapButton bouton;

const int NB_LED = 8;   // LED de l'anneau du kit A
const int TROUVE = 80;  // le trésor est trouvé à partir de cette force, en %

const int NB_NOTES = 4;
const int VICTOIRE[NB_NOTES] = {784, 988, 1175, 1568};  // sol, si, ré, sol

void afficher(float force, const char* message) {
  ecran.clear();
  ecran.title("TRÉSOR");
  ecran.gauge(force, 0, 100, STEAMI_YELLOW);
  ecran.subtitle(message, STEAMI_LIGHT);
  ecran.show();
}

// Autant de LED que de force, du vert (loin) au rouge (tout près)
void remplir(float force) {
  int allumees = lrintf(force * NB_LED / 100);  // au plus proche
  for (int i = 0; i < NB_LED; i++) {
    if (i < allumees) {
      int rouge = 255 * i / (NB_LED - 1);
      anneau.setPixel(i, rouge, 255 - rouge, 0);
    } else {
      anneau.setPixel(i, 0, 0, 0);
    }
  }
  anneau.show();
}

// Suit la sonde jusqu'à ce qu'elle soit au-dessus du trésor.
void chercher() {
  int affichee = -1;  // la jauge à l'écran, par pas de 5 % ; -1 : pas dessinée
  unsigned long dernierBip = millis();
  unsigned long attente = 0;  // en ms, du dernier bip au prochain
  float force = 0;
  while (force < TROUVE) {
    force = sonde.strength();
    if (isnan(force)) {  // la sonde est débranchée
      force = 0;
    }
    remplir(force);
    if (force > 0 && millis() - dernierBip >= attente) {
      // Plus aigu et plus rapproché tout près
      tone(SPEAKER, 800 + (int)force * 10, 30);
      dernierBip = millis();
      attente = 1000 - (int)force * 9;
    }
    if ((int)force / 5 != affichee) {
      affichee = (int)force / 5;
      afficher(force, "Cherche l'aimant");
    }
    delay(30);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
}

// Une chasse
void loop() {
  chercher();
  afficher(100, "Trouvé ! Appuyer");
  for (int i = 0; i < NB_NOTES; i++) {
    tone(SPEAKER, VICTOIRE[i], 120);
    delay(130);
  }
  bouton.wasPressed();  // oublier un appui fait pendant la chasse
  while (!bouton.wasPressed()) {
    delay(50);
  }
}
