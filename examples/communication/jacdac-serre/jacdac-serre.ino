// Serre automatique Jacdac. La fenêtre de la serre s'ouvre toute seule quand il
// fait trop chaud. Le curseur règle la température voulue, de 15 à 35 °C.
// Au-dessus, le servomoteur ouvre la fenêtre peu à peu : fermée à la
// température voulue, elle est grande ouverte 5 °C plus haut. Si l'air est très
// humide (80 % ou plus), elle reste entrouverte. L'anneau est bleu quand la
// fenêtre est fermée, vert quand elle est un peu ouverte, rouge quand elle est
// presque ouverte en grand.
//
// Matériel : les modules Slider et RGB Ring du kit Jacdac A de KittenBot, les
// modules Env Sensor et Servo du kit B avec un servomoteur sur la sortie 1, et
// une boîte transparente avec un volet en carton. Souffler de l'air tiède sur
// le capteur pour essayer.
//
// Alimentation : brancher aussi le module Power du kit B, avec son chargeur.
// Le connecteur de la carte ne fournit pas assez de courant pour un servomoteur.
//
// Pas encore essayé avec les vrais modules.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacEnvSensor capteur;
JacdacSlider curseur;
JacdacServo fenetre(0, 1);  // premier module Servo, sortie 1
JacdacRgbRing anneau;

const int VOULUE_MIN = 15;  // °C, curseur en bas
const int VOULUE_MAX = 35;  // °C, curseur en haut
const int ECART = 5;  // °C au-dessus de la voulue pour ouvrir en grand
const int HUMIDE = 80;  // %, à partir de là la fenêtre reste entrouverte
const int ENTROUVERTE = 30;  // %
const int ANGLE_OUVERT = 90;  // degrés, grande ouverte : à régler

int voulue = 25;

// L'ouverture de la fenêtre, de 0 (fermée) à 100 (grande ouverte)
int calculerOuverture(float temperature, float humidite) {
  if (isnan(temperature)) {  // le capteur est débranché
    return 0;
  }
  int ouverture = (temperature - voulue) * 100 / ECART;
  ouverture = constrain(ouverture, 0, 100);
  if (humidite >= HUMIDE && ouverture < ENTROUVERTE) {
    ouverture = ENTROUVERTE;
  }
  return ouverture;
}

void afficher(float temperature, int ouverture) {
  char ligne1[24];
  char ligne2[24];
  snprintf(ligne1, sizeof(ligne1), "Voulue : %d C", voulue);
  snprintf(ligne2, sizeof(ligne2), "Fenêtre : %d %%", ouverture);
  ecran.clear();
  ecran.gauge(temperature, 0, 50, STEAMI_YELLOW);
  ecran.title("SERRE");
  ecran.value(temperature, "C");
  ecran.subtitle(ligne1, ligne2, STEAMI_LIGHT);
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
}

void loop() {
  float position = curseur.position();
  if (!isnan(position)) {  // NAN : le curseur est débranché
    voulue = VOULUE_MIN + (int)(position * (VOULUE_MAX - VOULUE_MIN) / 100);
  }
  float temperature = capteur.temperature();
  int ouverture = calculerOuverture(temperature, capteur.humidity());
  fenetre.setAngle(ouverture * ANGLE_OUVERT / 100);
  if (ouverture == 0) {
    anneau.fill(0, 0, 255);
  } else if (ouverture < 70) {
    anneau.fill(0, 255, 0);
  } else {
    anneau.fill(255, 0, 0);
  }
  afficher(temperature, ouverture);
  delay(300);
}
