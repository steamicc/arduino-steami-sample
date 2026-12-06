// Robot KS4034F : suit une ligne noire sur fond blanc avec ses 3 capteurs
// infrarouges. Il avance si la ligne est au centre, corrige à gauche ou à
// droite sinon, et s'arrête en faisant clignoter ses LED s'il perd la ligne.
// Les LED du robot montrent le sens de la correction ; l'état des capteurs
// s'affiche sur le port série toutes les 50 ms.
// Portage du programme activites/robot-ks4034f-line-follower/main.py de
// micropython-steami-sample. Le pilote du robot (ks4034f.h, ks4034f.cpp) est
// recopié dans le dossier de chaque croquis du robot.
//
// Le bouton MENU de la carte arrête le robot (Ctrl+C dans l'original).
// Comme dans l'original, « Ligne au centre » est testé en premier : les cas
// « Virage à gauche » et « Virage à droite » ne sont jamais atteints.

#include "ks4034f.h"

KS4034F robot;

// Vitesses
const int FORWARD_SPEED = 30;
const int TURN_SPEED = 25;

volatile bool stopRequested = false;
bool running = false;

void onMenuPressed() {
  stopRequested = true;
}

void setLeds(LedState left, LedState right) {
  robot.setLed(LedCount::LEFT, left);
  robot.setLed(LedCount::RIGHT, right);
}

void setup() {
  Serial.begin(115200);
  delay(200);

  pinMode(MENU_BUTTON, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(MENU_BUTTON), onMenuPressed, FALLING);

  // Initialiser le robot
  if (!robot.begin()) {
    Serial.println("Robot KS4034F introuvable (pas de réponse à l'adresse I2C 0x30)");
    return;
  }

  Serial.println("Démonstration suivi de ligne");
  Serial.println("Le robot suit une ligne noire");
  Serial.println("Appuyez sur MENU pour arrêter\n");

  // Allumer les LEDs pour indiquer que le programme est actif
  setLeds(LedState::ON, LedState::ON);
  delay(500);
  setLeds(LedState::OFF, LedState::OFF);

  running = true;
}

void loop() {
  if (!running) {
    return;
  }
  if (stopRequested) {
    Serial.println("\n\nArrêt demandé par l'utilisateur");
    // Éteindre les LEDs et arrêter le robot
    setLeds(LedState::OFF, LedState::OFF);
    robot.cleanup();
    Serial.println("Robot arrêté proprement");
    running = false;
    return;
  }

  // Lire les trois capteurs
  int left = robot.readLineSensor(LineTrackingSensor::LEFT);
  int center = robot.readLineSensor(LineTrackingSensor::CENTER);
  int right = robot.readLineSensor(LineTrackingSensor::RIGHT);

  // Afficher l'état des capteurs (0 = noir, 1 = blanc)
  Serial.print("L:");
  Serial.print(left);
  Serial.print(" C:");
  Serial.print(center);
  Serial.print(" R:");
  Serial.print(right);
  Serial.print(" -> ");

  // Logique de suivi de ligne
  // 0 = ligne noire détectée, 1 = blanc

  if (center == 0) {
    // Ligne au centre - aller tout droit
    Serial.println("Tout droit");
    robot.moveForward(FORWARD_SPEED);
    setLeds(LedState::OFF, LedState::OFF);

  } else if (left == 0 && center == 1 && right == 1) {
    // Ligne à gauche - corriger à gauche
    Serial.println("Correction à gauche");
    robot.turnLeft(TURN_SPEED);
    setLeds(LedState::ON, LedState::OFF);

  } else if (right == 0 && center == 1 && left == 1) {
    // Ligne à droite - corriger à droite
    Serial.println("Correction à droite");
    robot.turnRight(TURN_SPEED);
    setLeds(LedState::OFF, LedState::ON);

  } else if (left == 0 && center == 0) {
    // Ligne à gauche et au centre - virage serré à gauche
    Serial.println("Virage à gauche");
    robot.turnLeft(TURN_SPEED + 5);
    setLeds(LedState::ON, LedState::OFF);

  } else if (right == 0 && center == 0) {
    // Ligne à droite et au centre - virage serré à droite
    Serial.println("Virage à droite");
    robot.turnRight(TURN_SPEED + 5);
    setLeds(LedState::OFF, LedState::ON);

  } else if (left == 0 && right == 0) {
    // Ligne des deux côtés - peut être un croisement ou une fin
    Serial.println("Intersection ou fin");
    robot.moveForward(FORWARD_SPEED);
    setLeds(LedState::ON, LedState::ON);

  } else {
    // Aucune ligne détectée - arrêter
    Serial.println("Ligne perdue - Arrêt");
    robot.stop();
    setLeds(LedState::ON, LedState::ON);
    delay(500);
    setLeds(LedState::OFF, LedState::OFF);
    delay(500);
  }

  delay(50);  // Petit délai pour la stabilité
}
