// Robot KS4034F : déplacements de base à 50 %. Le robot avance 2 s, recule
// 2 s, tourne à gauche 1 s puis à droite 1 s, avec un arrêt de 1 s entre
// chaque mouvement.
// Portage du programme activites/robot-ks4034f-simple/main.py de
// micropython-steami-sample. Le pilote du robot (ks4034f.h, ks4034f.cpp) est
// recopié dans le dossier de chaque croquis du robot.
//
// La démonstration se fait une fois, au démarrage (appuyer sur RESET pour la
// refaire) ; les messages s'affichent sur le port série.

#include "ks4034f.h"

KS4034F robot;

void setup() {
  Serial.begin(115200);
  delay(200);

  // Initialiser le robot
  if (!robot.begin()) {
    Serial.println("Robot KS4034F introuvable (pas de réponse à l'adresse I2C 0x30)");
    return;
  }

  Serial.println("Démonstration simple du robot KS4034F");

  // Avancer pendant 2 secondes
  Serial.println("Avancer...");
  robot.moveForward(50);
  delay(2000);

  // Arrêt
  Serial.println("Arrêt...");
  robot.stop();
  delay(1000);

  // Reculer pendant 2 secondes
  Serial.println("Reculer...");
  robot.moveBackward(50);
  delay(2000);

  // Arrêt
  Serial.println("Arrêt...");
  robot.stop();
  delay(1000);

  // Tourner à gauche pendant 1 seconde
  Serial.println("Tourner à gauche...");
  robot.turnLeft(50);
  delay(1000);

  // Arrêt
  Serial.println("Arrêt...");
  robot.stop();
  delay(1000);

  // Tourner à droite pendant 1 seconde
  Serial.println("Tourner à droite...");
  robot.turnRight(50);
  delay(1000);

  // Arrêt final
  Serial.println("Arrêt final...");
  robot.stop();

  Serial.println("Démonstration terminée!");

  // Toujours arrêter le robot à la fin
  robot.cleanup();
}

void loop() {
}
