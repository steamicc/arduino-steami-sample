// Antivol Jacdac. Une alarme pour un objet précieux : l'accéléromètre, fixé
// dessus, sent qu'on le déplace. Un aimant sert de clé. L'approcher du capteur
// d'aimant met l'alarme en marche : reposer alors l'objet et ne plus y toucher
// pendant 3 secondes. Ensuite, si l'objet bouge ou si on débranche
// l'accéléromètre, la sirène sonne, l'anneau clignote en rouge et le module
// Haptic vibre. Approcher de nouveau l'aimant arrête tout.
//
// Matériel : les modules Magnet Sensor et RGB Ring du kit Jacdac A de
// KittenBot, les modules Accelerometer et Haptic Output du kit B, et un aimant.
//
// Pas encore essayé avec les vrais modules.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacAccelerometer objet;
JacdacMagnetSensor serrure;
JacdacHaptic vibreur;
JacdacRgbRing anneau;

const float SEUIL = 0.3;  // en g : plus petit, l'alarme est plus sensible
const int POSE_S = 3;  // secondes pour reposer l'objet

void afficher(const char* message, SteamiRgb couleur, const char* conseil) {
  ecran.clear();
  ecran.title("ANTIVOL");
  ecran.text(message, SteamiAt::CENTER, couleur);
  ecran.subtitle(conseil, STEAMI_LIGHT);
  ecran.show();
}

void attendreCle() {
  while (!serrure.wasDetected()) {
    delay(50);
  }
}

// Vrai si l'objet n'est plus dans sa position de repos, ou si son module est
// débranché.
bool aBouge(const JacdacForces& repos) {
  JacdacForces g = objet.read();
  float ecart = fabsf(g.x - repos.x) + fabsf(g.y - repos.y) + fabsf(g.z - repos.z);
  return !(ecart < SEUIL);  // vrai aussi pour NAN
}

// Attend la clé ou un vol ; vrai pour un vol.
bool surveiller() {
  JacdacForces repos = objet.read();
  while (!serrure.wasDetected()) {
    if (aBouge(repos)) {
      return true;
    }
    delay(50);
  }
  return false;
}

// La sirène, jusqu'à la clé
void sonner() {
  afficher("AU VOLEUR !", STEAMI_RED, "Aimant : arrêter");
  bool allume = false;
  while (!serrure.wasDetected()) {
    allume = !allume;
    if (allume) {
      anneau.fill(255, 0, 0);
      vibreur.vibrate(200);
      tone(SPEAKER, 1200, 200);
    } else {
      anneau.clear();
      tone(SPEAKER, 800, 200);
    }
    delay(200);
  }
  noTone(SPEAKER);
  vibreur.vibrate(0);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
}

// Une mise en marche, jusqu'à l'arrêt
void loop() {
  anneau.fill(0, 255, 0);
  afficher("Arrêté", STEAMI_GREEN, "Aimant : marche");
  attendreCle();
  tone(SPEAKER, 880, 100);
  anneau.fill(255, 120, 0);
  for (int reste = POSE_S; reste > 0; reste--) {
    char message[24];
    snprintf(message, sizeof(message), "Poser : %d", reste);
    afficher(message, STEAMI_YELLOW, "Ne plus bouger");
    delay(1000);
  }
  if (!objet.isConnected()) {
    afficher("Pas de module", STEAMI_RED, "Accelerometer");
    delay(2000);
    return;
  }
  serrure.wasDetected();  // oublier la clé pendant l'attente
  anneau.fill(0, 0, 255);
  afficher("En garde", STEAMI_LIGHT, "Aimant : arrêter");
  if (surveiller()) {
    sonner();
  }
  tone(SPEAKER, 440, 100);
}
