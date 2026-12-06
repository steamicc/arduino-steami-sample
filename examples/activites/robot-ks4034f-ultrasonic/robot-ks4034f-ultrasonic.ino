// Robot KS4034F : évitement d'obstacles avec le capteur à ultrason. Le robot
// avance à 35 % ; sous 20 cm, il allume ses LED, s'arrête, recule 0,5 s puis
// tourne à droite 0,7 s. La distance s'affiche sur le port série toutes les
// 200 ms.
// Portage du programme activites/robot-ks4034f-ultrasonic/main.py de
// micropython-steami-sample. Le pilote du robot (ks4034f.h, ks4034f.cpp) est
// recopié dans le dossier de chaque croquis du robot.
//
// Le bouton MENU de la carte arrête le robot (Ctrl+C dans l'original), à la
// fin de la manœuvre en cours.
// Comme dans l'original, une distance de 0 (pas d'écho) compte comme une voie
// libre, et sans écho le capteur redonne sa dernière mesure valide.

#include "ks4034f.h"

KS4034F robot;

// Distance de sécurité en cm
const int SAFE_DISTANCE = 20;

volatile bool stopRequested = false;
bool running = false;

void onMenuPressed() {
  stopRequested = true;
}

void setLeds(LedState state) {
  robot.setLed(LedCount::LEFT, state);
  robot.setLed(LedCount::RIGHT, state);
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

  Serial.println("Démonstration évitement d'obstacles");
  Serial.print("Distance de sécurité: ");
  Serial.print(SAFE_DISTANCE);
  Serial.println(" cm");
  Serial.println("Appuyez sur MENU pour arrêter\n");

  running = true;
}

void loop() {
  if (!running) {
    return;
  }
  if (stopRequested) {
    Serial.println("\n\nArrêt demandé par l'utilisateur");
    // Éteindre les LEDs et arrêter le robot
    setLeds(LedState::OFF);
    robot.cleanup();
    Serial.println("Robot arrêté proprement");
    running = false;
    return;
  }

  // Mesurer la distance
  int distance = robot.readUltrasonic();
  Serial.print("Distance: ");
  Serial.print(distance);
  Serial.print(" cm");

  if (distance < SAFE_DISTANCE && distance > 0) {
    // Obstacle proche - alerter et éviter
    Serial.println(" - OBSTACLE!");

    // Allumer les LEDs (alerte)
    setLeds(LedState::ON);

    // Arrêter
    robot.stop();
    delay(300);

    // Reculer
    Serial.println("  -> Reculer...");
    robot.moveBackward(40);
    delay(500);

    // Tourner à droite pour éviter
    Serial.println("  -> Tourner...");
    robot.turnRight(50);
    delay(700);

    // Éteindre les LEDs
    setLeds(LedState::OFF);

  } else {
    // Voie libre - avancer
    Serial.println(" - OK");
    robot.moveForward(35);
  }

  delay(200);
}
