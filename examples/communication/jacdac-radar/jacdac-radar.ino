// Radar de recul Jacdac : le buzzer fait des bips de plus en plus rapprochés
// quand un obstacle approche, comme dans une voiture qui recule. Sous 10 cm, le
// son est continu. Au-delà de 1 m, le radar se tait. L'écran affiche la
// distance, et une barre qui se remplit.
//
// Matériel : le module Sonar Sensor du Climate Action Kit de Forward Education,
// branché sur le connecteur Jacdac de la carte, l'écran et le buzzer. Viser une
// surface plane et dure, comme un livre. Sans le module, le radar se tait et
// l'écran le dit.
#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacSonarSensor capteur;

const float LOIN = 100;     // cm : au-delà, le radar se tait
const float PRES = 10;      // cm : en dessous, le son est continu
const int PAUSE_MAX = 700;  // ms entre deux bips, à la distance LOIN
const int NOTE = 1000;      // Hz

const int SILENCE = -1;

// La pause entre deux bips en ms, 0 pour un son continu, SILENCE sans obstacle.
int pauseBips(float distance) {
  if (isnan(distance) || distance > LOIN) {  // NAN : le module est débranché
    return SILENCE;
  }
  if (distance <= PRES) {
    return 0;
  }
  return lrintf((distance - PRES) / (LOIN - PRES) * PAUSE_MAX);
}

void afficher(float distance) {
  ecran.clear();
  ecran.title("RADAR");
  if (isnan(distance)) {
    ecran.subtitle("Module absent", STEAMI_LIGHT);
  } else {
    SteamiRgb couleur = STEAMI_GREEN;
    if (distance <= PRES) {
      couleur = STEAMI_RED;
    } else if (distance <= LOIN / 2) {
      couleur = STEAMI_YELLOW;
    }
    ecran.value((int)lrintf(distance), "cm", couleur);
    ecran.bar(max(0.0f, LOIN - distance), LOIN, couleur);
  }
  ecran.show();
}

void setup() {
  Serial.begin(115200);  // un module absent y est signalé (J01)
  ecran.begin();
}

void loop() {
  float distance = capteur.distance();
  afficher(distance);
  int attente = pauseBips(distance);
  if (attente == SILENCE) {
    noTone(SPEAKER);
    delay(100);
    return;
  }
  tone(SPEAKER, NOTE);
  delay(50);
  if (attente > 0) {
    noTone(SPEAKER);
    delay(attente);
  }
}
