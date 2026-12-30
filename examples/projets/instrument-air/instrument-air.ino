// Petit projet : un instrument à air.
//
// Jouer sans toucher la carte : la main, au-dessus du capteur de distance,
// choisit une note, et l'inclinaison de la carte choisit l'octave.
//   De 5 à 35 cm   cinq notes, une tous les 6 cm : DO, RE, MI, SOL, LA, de la
//                  plus grave à la plus aiguë
//   Carte à plat   octave du milieu ; penchée à gauche, plus grave ; penchée à
//                  droite, plus aiguë
//   Main retirée   silence
// Ces cinq notes forment une gamme pentatonique : jouées dans n'importe quel
// ordre, elles vont bien ensemble. L'écran montre cinq lames, comme celles d'un
// xylophone, et remplit celle qui joue. Le moniteur série (115200 bauds) écrit
// chaque nouvelle note :
//   SOL medium : 784 Hz
//
// Monter d'une octave, c'est doubler la fréquence : DO vaut 262, 523 ou 1046 Hz.
//
// Une main n'est jamais immobile. À la limite entre deux notes, le son
// hésiterait : pour changer de note, la main doit donc dépasser la limite d'un
// centimètre (MARGE).
//
// Pour aller plus loin : remplacer la gamme par DO, RE, FA, SOL, LA, ou allumer
// la LED selon l'octave.
//
// Matériel : le capteur de distance, l'accéléromètre, le buzzer et l'écran de la
// carte, sur toutes les révisions.
// Jumeau du programme MicroPython projets/instrument-air de micropython-steami-sample.

#include <SteamiAccelerometer.h>
#include <SteamiDistance.h>
#include <SteamiScreen.h>

const int NB_NOTES = 5;
const char* const NOMS[NB_NOTES] = {"DO", "RE", "MI", "SOL", "LA"};
const float FREQUENCES[NB_NOTES] = {261.6f, 293.7f, 329.6f, 392, 440};
const char* const OCTAVES[3] = {"grave", "medium", "aigu"};
const int SILENCE = -1;
const int DEBUT = 50;    // en mm : plus près, silence
const int PAS = 60;      // en mm : la place de chaque note
const int MARGE = 10;    // en mm
const int ABSENCES = 3;  // une ou deux mesures manquées ne coupent pas le son

SteamiScreen ecran;
SteamiDistance capteur;
SteamiAccelerometer accelerometre;

int note = SILENCE;
int octave = 1;
int absences = 0;

// Le rang de la note à cette distance, ou SILENCE ; garde l'ancienne note tant
// que la main reste proche.
int choisirNote(int mm, int ancienne) {
  if (ancienne != SILENCE) {
    int bas = DEBUT + ancienne * PAS;
    if (mm >= bas - MARGE && mm < bas + PAS + MARGE) {
      return ancienne;
    }
  }
  if (mm >= DEBUT && mm < DEBUT + NB_NOTES * PAS) {
    return (mm - DEBUT) / PAS;
  }
  return SILENCE;
}

// 0, 1 ou 2 ; il faut pencher un peu plus pour changer d'octave que pour y rester.
int choisirOctave(float penche, int ancienne) {
  float seuil = ancienne == 1 ? 0.35f : 0.25f;  // en g : environ 20 et 15 degrés
  if (penche < -seuil) {
    return 0;
  }
  if (penche > seuil) {
    return 2;
  }
  return 1;
}

void dessiner() {
  int pas = ecran.radius() / 4;
  ecran.clear();
  ecran.title(note == SILENCE ? "..." : NOMS[note], STEAMI_LIGHT);
  for (int i = 0; i < NB_NOTES; i++) {
    int hauteur = pas * (7 - i) / 2;  // les lames longues sont les plus graves
    int x = ecran.centerX() + (2 * i - NB_NOTES) * pas / 2;
    ecran.rect(x, ecran.centerY() - hauteur / 2, pas * 3 / 4, hauteur, STEAMI_GREEN, i == note);
  }
  ecran.subtitle(OCTAVES[octave]);
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  bool pret = capteur.begin();
  pret = accelerometre.begin() && pret;
  if (!pret) {
    Serial.println("Un capteur ne répond pas");
    while (true) {
      delay(1000);
    }
  }
  capteur.setFast();  // une mesure toutes les 40 ms environ
  Serial.println("Placer la main au-dessus du capteur de distance");
  dessiner();
}

void loop() {
  int nouvelle = choisirNote(capteur.read(), note);  // attend la mesure suivante
  absences = nouvelle == SILENCE ? absences + 1 : 0;
  if (absences > 0 && absences < ABSENCES) {
    nouvelle = note;
  }
  int inclinaison = choisirOctave(accelerometre.y(), octave);
  if (nouvelle == note && inclinaison == octave) {
    return;
  }

  note = nouvelle;
  octave = inclinaison;
  if (note == SILENCE) {
    noTone(SPEAKER);
  } else {
    int frequence = lroundf(FREQUENCES[note] * (1 << octave));
    tone(SPEAKER, frequence);
    char ligne[32];
    snprintf(ligne, sizeof(ligne), "%s %s : %d Hz", NOMS[note], OCTAVES[octave], frequence);
    Serial.println(ligne);
  }
  dessiner();
}
