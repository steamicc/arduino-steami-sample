// Trésor les yeux fermés Jacdac. Une chasse au trésor sans rien voir ni
// entendre. Un joueur cache un aimant sous l'un de plusieurs gobelets. Le
// chercheur ferme les yeux, tient le module Haptic dans une main et promène le
// capteur d'aimant avec l'autre. Plus l'aimant est proche, plus les vibrations
// sont fortes et rapprochées. À partir de 80 %, une longue vibration annonce le
// trésor. L'écran montre la force aux spectateurs. Éloigner alors le capteur de
// l'aimant, puis appuyer sur le bouton carré pour relancer une chasse.
//
// Matériel : les modules Magnet Sensor et Keycap Button du kit Jacdac A de
// KittenBot, le module Haptic Output du kit B, un aimant et quelques gobelets
// opaques. Le capteur ignore les champs faibles : sa force vaut 0 en dessous
// d'environ 12 %.
//
// Pas encore essayé avec les vrais modules.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacMagnetSensor sonde;
JacdacHaptic vibreur;
JacdacKeycapButton bouton;

const int TROUVE = 80;  // le trésor est trouvé à partir de cette force, en %

void afficher(int force, const char* message) {
  ecran.clear();
  ecran.title("TRÉSOR");
  ecran.gauge(force, 0, 100, STEAMI_YELLOW);
  ecran.subtitle(message, STEAMI_LIGHT);
  ecran.show();
}

// Suit la sonde jusqu'à ce qu'elle soit au-dessus du trésor.
void chercher() {
  int affichee = -1;  // la jauge à l'écran, par pas de 5 %
  unsigned long derniere = millis();  // la dernière vibration
  unsigned long attente = 0;  // en ms, jusqu'à la suivante
  while (true) {
    float mesure = sonde.strength();
    int force = isnan(mesure) ? 0 : (int)mesure;  // NAN : sonde débranchée
    if (force >= TROUVE) {
      return;
    }
    if (force > 0 && millis() - derniere >= attente) {
      vibreur.vibrate(80, 40 + force * 60 / 100);  // plus fort tout près
      derniere = millis();
      attente = 1000 - force * 10;  // et plus rapproché
    }
    if (force / 5 != affichee) {
      affichee = force / 5;
      afficher(force, "Yeux fermés !");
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
  vibreur.vibrate(1500);
  afficher(100, "Trouvé ! Appuyer");
  bouton.wasPressed();  // oublier un appui fait pendant la chasse
  while (!bouton.wasPressed()) {
    delay(50);
  }
}
