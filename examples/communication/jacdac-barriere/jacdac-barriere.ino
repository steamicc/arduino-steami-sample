// Barrière de parking Jacdac. Un appui sur le bouton carré lève la barrière et
// l'anneau passe du rouge au vert. Le capteur de lumière, posé au sol sous la
// barrière, voit passer la voiture : elle lui cache la lumière. Une fois la
// voiture passée, la barrière redescend, et l'écran compte une voiture de plus.
// Si une voiture s'arrête dessous, la barrière attend ; si elle arrive pendant
// la descente, la barrière remonte. Sans voiture, la barrière se referme au
// bout de 8 secondes.
//
// Matériel : les modules Keycap Button, Light Sensor et RGB Ring du kit Jacdac
// A de KittenBot, le module Servo du kit B avec un servomoteur sur la sortie 1,
// un bras en carton et une petite voiture. Garder le capteur bien éclairé.
//
// Alimentation : brancher aussi le module Power du kit B, avec son chargeur.
// Le connecteur de la carte ne fournit pas assez de courant pour un servomoteur.
//
// Pas encore essayé avec les vrais modules.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacKeycapButton bouton;
JacdacLightSensor capteur;
JacdacRgbRing anneau;
JacdacServo barriere(0, 1);  // premier module Servo, sortie 1

const int FERMEE = 0;  // angles du servomoteur, en degrés : à régler
const int OUVERTE = 90;
const int PAS = 5;  // la barrière tourne de 5 degrés à la fois
const unsigned long ATTENTE_MS = 8000;  // sans voiture, elle se referme
const int OMBRE = 60;  // voiture présente sous 60 % de la lumière habituelle

int voitures = 0;
float habituelle = NAN;  // la lumière sans voiture, mesurée barrière fermée

void afficher(const char* message, SteamiRgb couleur) {
  char compte[24];
  snprintf(compte, sizeof(compte), "Voitures : %d", voitures);
  ecran.clear();
  ecran.title("PARKING");
  ecran.text(message, SteamiAt::CENTER, couleur);
  ecran.subtitle(compte, STEAMI_LIGHT);
  ecran.show();
}

bool voitureDessous() {
  // Sans capteur, la mesure vaut NAN et la comparaison est fausse
  return capteur.lightLevel() < habituelle * OMBRE / 100;
}

// Lève la barrière depuis cet angle.
void ouvrir(int angle) {
  anneau.fill(0, 255, 0);
  afficher("Passez", STEAMI_GREEN);
  while (angle < OUVERTE) {
    angle += PAS;
    barriere.setAngle(angle);
    delay(30);
  }
}

// Vrai si une voiture est passée, faux si aucune n'est venue.
bool attendrePassage() {
  unsigned long debut = millis();
  bool vue = false;
  while (true) {
    if (voitureDessous()) {
      vue = true;
    } else if (vue) {
      return true;
    } else if (millis() - debut > ATTENTE_MS) {
      return false;
    }
    delay(50);
  }
}

// Baisse la barrière ; elle remonte si une voiture arrive dessous, et la compte.
void fermer() {
  anneau.fill(255, 0, 0);
  afficher("Stop", STEAMI_RED);
  int angle = OUVERTE;
  while (angle > FERMEE) {
    if (voitureDessous()) {
      tone(SPEAKER, 400, 200);
      ouvrir(angle);
      while (voitureDessous()) {
        delay(50);
      }
      voitures++;
      delay(500);
      anneau.fill(255, 0, 0);
      afficher("Stop", STEAMI_RED);
      angle = OUVERTE;
    }
    angle -= PAS;
    barriere.setAngle(angle);
    delay(30);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  afficher("Appuyer", STEAMI_RED);
}

void loop() {
  // Répéter l'angle et la couleur : un module rebranché les reprend.
  barriere.setAngle(FERMEE);
  anneau.fill(255, 0, 0);
  float lumiere = capteur.lightLevel();
  if (!isnan(lumiere)) {  // NAN : le capteur est débranché
    habituelle = lumiere;
  }
  if (bouton.wasPressed()) {
    tone(SPEAKER, 880, 100);
    ouvrir(FERMEE);
    if (attendrePassage()) {
      voitures++;
    }
    delay(500);
    fermer();
    bouton.wasPressed();  // oublier un appui fait pendant le passage
    afficher("Appuyer", STEAMI_RED);
  }
  delay(100);
}
