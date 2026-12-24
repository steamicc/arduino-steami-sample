// Petit projet : mesurer une vitesse sans contact.
//
// Poser la carte écran vers le haut et approcher la main, ou laisser descendre
// un objet tenu au-dessus. Le capteur de distance chronomètre le passage entre
// deux lignes invisibles, à 60 cm puis à 20 cm. La vitesse est la distance
// entre les lignes divisée par le temps.
//
// Reculer au-delà de 60 cm avant de recommencer. Le capteur ne fait que cinq
// mesures par seconde : la vitesse est approchée, et un passage trop rapide est
// refusé.
//
// Pour aller plus loin : comparer une feuille à plat et une boule de papier
// tenues à la même hauteur, ou convertir en km/h (multiplier par 3,6).
//
// Matériel : le capteur de distance et l'écran de la carte, sur toutes les
// révisions.

#include <SteamiScreen.h>
#include <SteamiDistance.h>

const int LIGNE_LOIN = 600;  // mm
const int LIGNE_PRES = 200;  // mm
const float LONGUEUR_M = (LIGNE_LOIN - LIGNE_PRES) / 1000.0;
// En dessous, moins de deux mesures : le capteur en fait cinq par seconde
const float DUREE_MIN_S = 0.35;

SteamiScreen ecran;
SteamiDistance telemetre;

float vitesse = 0;  // m/s
float record = 0;

// La distance en mm ; très grande quand rien n'est devant.
int distance() {
  int mm = telemetre.read();
  return mm > 0 ? mm : 9999;
}

void dire(const char* texte) {
  Serial.println(texte);
  ecran.clear();
  ecran.title("Vitesse");
  ecran.text(texte);
  ecran.show();
}

void afficher() {
  // Le record en centièmes : 114 s'écrit 1.14
  int centiemes = lrintf(record * 100);
  char texte[24];
  snprintf(texte, sizeof(texte), "Record %d.%02d", centiemes / 100, centiemes % 100);
  ecran.clear();
  ecran.title("Vitesse");
  ecran.value(vitesse, "m/s");
  ecran.subtitle(texte, STEAMI_GREEN);
  ecran.show();
}

// Attend que plus rien ne soit devant la première ligne.
void attendreVoieLibre() {
  if (distance() < LIGNE_LOIN) {
    dire("Reculer");
    while (distance() < LIGNE_LOIN) {
      delay(5);
    }
    afficher();
  }
}

// Attend la seconde ligne ; faux si l'objet repart avant de l'atteindre.
bool atteintSecondeLigne() {
  int mm = distance();
  while (mm > LIGNE_PRES && mm < LIGNE_LOIN) {
    delay(5);
    mm = distance();
  }
  return mm <= LIGNE_PRES;
}

void noterVitesse(float secondes) {
  vitesse = LONGUEUR_M / secondes;
  record = max(record, vitesse);
  Serial.print(vitesse, 2);
  Serial.print(" m/s, en ");
  Serial.print(secondes, 2);
  Serial.println(" s");
  afficher();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  ecran.setDecimals(2);
  telemetre.begin();
  afficher();
  Serial.println("Approcher la main de 60 cm à 20 cm");
}

void loop() {
  attendreVoieLibre();
  // Attendre le passage de la première ligne
  while (distance() >= LIGNE_LOIN) {
    delay(5);
  }
  unsigned long debut = micros();
  if (!atteintSecondeLigne()) {
    return;
  }
  float secondes = (micros() - debut) / 1000000.0f;
  if (secondes < DUREE_MIN_S) {
    dire("Trop vite");
    delay(1500);
    afficher();
    return;
  }
  noterVitesse(secondes);
  delay(2500);
}
