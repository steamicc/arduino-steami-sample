// Robot KS4034F : teste les 4 moteurs un par un. Chaque moteur tourne 1 s en
// avant puis 1 s en arrière à 25 %, puis le robot s'arrête.
// Portage du programme activites/robot-ks4034f-control-motors/main.py de
// micropython-steami-sample. Le pilote du robot (ks4034f.h, ks4034f.cpp) est
// recopié dans le dossier de chaque croquis du robot.
//
// La carte STeaMi est branchée sur le connecteur du robot Keyestudio KS4034F ;
// les messages s'affichent sur le port série. Le test se fait une fois, au
// démarrage (appuyer sur RESET pour le refaire).

#include "ks4034f.h"

KS4034F robot;

// Un moteur : 1 s en avant, 1 s en arrière, à 25 %.
void testMotor(MotorPosition position) {
  robot.motor(position, MotorDirection::FORWARD, 25);
  delay(1000);
  robot.motor(position, MotorDirection::BACK, 25);
  delay(1000);
}

void setup() {
  Serial.begin(115200);
  delay(200);

  // Initialiser le robot
  if (!robot.begin()) {
    Serial.println("Robot KS4034F introuvable (pas de réponse à l'adresse I2C 0x30)");
    return;
  }

  Serial.println("Test des 4 moteurs du robot KS4034F");

  // Test moteur Avant-Droit (M1)
  Serial.println("\n1. Test Moteur Avant-Droit (UPPER_RIGHT)");
  testMotor(MotorPosition::UPPER_RIGHT);
  robot.stop();

  // Test moteur Avant-Gauche (M2)
  Serial.println("\n2. Test Moteur Avant-Gauche (UPPER_LEFT)");
  testMotor(MotorPosition::UPPER_LEFT);
  robot.stop();

  // Test moteur Arrière-Droit (M3)
  Serial.println("\n3. Test Moteur Arrière-Droit (LOWER_RIGHT)");
  testMotor(MotorPosition::LOWER_RIGHT);
  robot.stop();

  // Test moteur Arrière-Gauche (M4)
  Serial.println("\n4. Test Moteur Arrière-Gauche (LOWER_LEFT)");
  testMotor(MotorPosition::LOWER_LEFT);

  robot.stop();
  Serial.println("\nTest terminé - Tous les moteurs arrêtés");

  robot.cleanup();
}

void loop() {
}
