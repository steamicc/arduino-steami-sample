// Thermomètre à aiguille Jacdac : un servo sert d'aiguille. Il tourne de 180 à
// 0 degrés quand la température passe de 10 à 40 °C. Dessiner un cadran en
// demi-cercle sur du carton, le coller derrière le servo, et placer une
// graduation tous les 5 °C, soit tous les 30 degrés. L'écran affiche la même
// température, pour régler le cadran.
//
// Si l'aiguille tourne à l'envers du cadran, échanger les valeurs de
// ANGLE_FROID et ANGLE_CHAUD.
//
// Matériel : les modules Env Sensor, Servo et Power du kit Jacdac B de
// KittenBot, branchés sur le connecteur Jacdac de la carte, un servo sur la
// sortie 1, une aiguille en carton et l'écran. Le servo demande plus de courant
// que le connecteur de la carte n'en donne : brancher aussi le module Power,
// avec son chargeur (sans lui, une ligne J05 s'affiche).

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacEnvSensor capteur;
JacdacServo aiguille(0, 1);  // premier module Servo, sortie 1

const float FROID = 10;  // les deux bouts du cadran, en °C
const float CHAUD = 40;
const float ANGLE_FROID = 180;  // la position du servo à chaque bout, en degrés
const float ANGLE_CHAUD = 0;

// La position du servo ; l'aiguille s'arrête au bout du cadran.
float anglePour(float temperature) {
  float part = (constrain(temperature, FROID, CHAUD) - FROID) / (CHAUD - FROID);
  return ANGLE_FROID + part * (ANGLE_CHAUD - ANGLE_FROID);
}

void setup() {
  Serial.begin(115200);  // un module absent y est signalé (J01)
  ecran.begin();
}

void loop() {
  float temperature = capteur.temperature();
  ecran.clear();
  ecran.gauge(temperature, FROID, CHAUD);
  ecran.title("TEMPÉRATURE");
  ecran.value(temperature, "°C");
  ecran.show();
  if (!isnan(temperature)) {  // NAN si le capteur est débranché : l'aiguille ne bouge pas
    aiguille.setAngle(anglePour(temperature));
  }
  delay(1000);
}
