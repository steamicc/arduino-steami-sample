// Thérémine Jacdac : un instrument de musique sans clavier. Le curseur choisit
// la note, sur la gamme de do majeur et deux octaves : le buzzer la joue en
// continu, l'anneau de LED prend sa couleur et l'écran affiche son nom.
// Approcher la main du capteur de lumière, sans le toucher, fait trembler la
// note (vibrato) : plus la main cache le capteur, plus la note tremble. Le
// bouton carré coupe et remet le son.
//
// Matériel : les modules Slider, Light Sensor, RGB Ring et Keycap Button du kit
// Jacdac A de KittenBot, branchés sur le connecteur Jacdac de la carte. Le
// capteur de lumière mesure la lumière de la pièce au démarrage : ne pas le
// cacher à ce moment-là.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacSlider curseur;
JacdacLightSensor capteur;
JacdacRgbRing anneau;
JacdacKeycapButton bouton;

const char* const NOMS[7] = {"Do", "Ré", "Mi", "Fa", "Sol", "La", "Si"};
// La gamme de do majeur, en demi-tons au-dessus de do
const int DEMI_TONS[7] = {0, 2, 4, 5, 7, 9, 11};
const float DO = 261.63;  // fréquence du do du milieu, en Hz

struct Couleur {
  int rouge, vert, bleu;  // de 0 à 255
};

float reference = NAN;  // la lumière de la pièce, main loin du capteur
bool son = true;
int affichee = -1;  // la note que montre l'écran, -1 : aucune encore
int etape = 0;      // fait avancer le vibrato

// Couleur de l'arc-en-ciel pour t de 0 à 255
Couleur roue(int t) {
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

void afficher(const char* nom) {
  int taille = ecran.width() > 128 ? 4 : 2;  // taille du nom de la note
  ecran.clear();
  ecran.title("THÉRÉMINE");
  int x = (ecran.width() - ecran.textWidth(nom, taille)) / 2;
  int y = (ecran.height() - ecran.textHeight(taille)) / 2;
  ecran.text(nom, x, y, STEAMI_WHITE, taille);
  ecran.subtitle("Curseur : note", "Main : vibrato", STEAMI_LIGHT);
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
}

void loop() {
  if (bouton.wasPressed()) {
    son = !son;
  }
  float position = curseur.position();
  if (isnan(position) || !son) {  // pas de curseur, ou son coupé
    noTone(SPEAKER);
    delay(50);
    return;
  }

  // 15 notes, de 0 à 14 : deux octaves, de do à do
  int rang = min(14, (int)(position * 15 / 100));
  int octave = rang / 7;
  int degre = rang % 7;
  float frequence = DO * pow(2, (DEMI_TONS[degre] + 12 * octave) / 12.0);

  float lumiere = capteur.lightLevel();
  // Pas encore de référence, ou prise dans le noir complet : la reprendre
  if (isnan(reference) || reference <= 0) {
    reference = lumiere;
  }
  if (reference > 0 && !isnan(lumiere)) {
    // 0 sans la main, 1 quand elle cache tout le capteur
    float ombre = constrain((reference - lumiere) / reference, 0, 1);
    // La note tremble de 4 % au plus.
    frequence *= 1 + 0.04 * ombre * sin(etape * 1.3);
  }
  tone(SPEAKER, (int)frequence);

  if (rang != affichee) {
    affichee = rang;
    Couleur c = roue(rang * 256 / 15);
    anneau.fill(c.rouge, c.vert, c.bleu);
    afficher(NOMS[degre]);
  }
  etape++;
  delay(30);
}
