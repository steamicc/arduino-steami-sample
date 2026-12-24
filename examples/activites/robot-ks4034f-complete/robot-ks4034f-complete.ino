// Robot KS4034F : banc de test complet (moteurs, mouvements, LED, servo,
// capteurs de ligne, ultrason) et deux démonstrations (évitement d'obstacles,
// suivi de ligne), 20 s chacune.
// Portage du programme activites/robot-ks4034f-complete/main.py de
// micropython-steami-sample. Le pilote du robot (ks4034f.h, ks4034f.cpp) est
// recopié dans le dossier de chaque croquis du robot.
//
// Au démarrage, le croquis lance runAllTests(), puis attend un choix sur le
// port série : un chiffre lance un test ou une démo (dans l'original, on
// appelait les fonctions depuis le REPL). runAllTests() enchaîne les six tests
// (moteurs, mouvements, LED, servo, capteurs de ligne, ultrason), environ
// 45 secondes en tout, sans les démos ; les touches 1 à 6 du menu les lancent
// un par un.
// Le bouton MENU de la carte arrête le test ou la démo en cours (Ctrl+C dans
// l'original).

#include "ks4034f.h"

KS4034F robot;
bool robotFound = false;

volatile bool stopRequested = false;

void onMenuPressed() {
  stopRequested = true;
}

// Attend ms millisecondes, ou moins si le bouton MENU est appuyé.
void pause(unsigned long ms) {
  unsigned long start = millis();
  while (!stopRequested && millis() - start < ms) {
    delay(10);
  }
}

// Test des moteurs individuels
void testMotors() {
  Serial.println("Test des moteurs individuels...");

  const char* const names[] = {"Avant-Gauche", "Arrière-Gauche", "Avant-Droit", "Arrière-Droit"};
  const MotorPosition positions[] = {
    MotorPosition::UPPER_LEFT, MotorPosition::LOWER_LEFT,
    MotorPosition::UPPER_RIGHT, MotorPosition::LOWER_RIGHT,
  };

  for (int i = 0; i < 4 && !stopRequested; i++) {
    Serial.printf("Moteur %s - Avant\n", names[i]);
    robot.motor(positions[i], MotorDirection::FORWARD, 50);
    pause(1000);

    Serial.printf("Moteur %s - Arrière\n", names[i]);
    robot.motor(positions[i], MotorDirection::BACK, 50);
    pause(1000);

    robot.stop();
    pause(500);
  }
}

// Un mouvement de base : 2 s à 50 %, puis 1 s d'arrêt.
void testMovement(const char* name, void (KS4034F::*move)(int)) {
  if (stopRequested) {
    return;
  }
  Serial.printf("%s...\n", name);
  (robot.*move)(50);
  pause(2000);
  robot.stop();
  pause(1000);
}

// Test des mouvements de base
void testMovements() {
  Serial.println("\nTest des mouvements de base...");

  testMovement("Avancer", &KS4034F::moveForward);
  testMovement("Reculer", &KS4034F::moveBackward);
  testMovement("Tourner à gauche", &KS4034F::turnLeft);
  testMovement("Tourner à droite", &KS4034F::turnRight);
}

// Test des LEDs colorées
void testLeds() {
  Serial.println("\nTest des LEDs...");

  const char* const names[] = {"LED Gauche", "LED Droite"};
  const LedCount leds[] = {LedCount::LEFT, LedCount::RIGHT};

  for (int i = 0; i < 2 && !stopRequested; i++) {
    Serial.printf("%s - ON\n", names[i]);
    robot.setLed(leds[i], LedState::ON);
    pause(1000);

    Serial.printf("%s - OFF\n", names[i]);
    robot.setLed(leds[i], LedState::OFF);
    pause(500);
  }
  if (stopRequested) {
    return;
  }

  // Allumer les deux en même temps
  Serial.println("Les deux LEDs - ON");
  robot.setLed(LedCount::LEFT, LedState::ON);
  robot.setLed(LedCount::RIGHT, LedState::ON);
  pause(1000);

  // Éteindre les deux
  Serial.println("Les deux LEDs - OFF");
  robot.setLed(LedCount::LEFT, LedState::OFF);
  robot.setLed(LedCount::RIGHT, LedState::OFF);
}

// Test du servo moteur
void testServo() {
  Serial.println("\nTest du servo...");

  const int angles[] = {-90, -45, 0, 45, 90, 0};

  for (int angle : angles) {
    if (stopRequested) {
      return;
    }
    Serial.printf("Angle: %d°\n", angle);
    robot.setServoAngle(angle);
    pause(1000);
  }
}

// Test des capteurs de suivi de ligne
void testLineTracking() {
  Serial.println("\nTest des capteurs de ligne (10 lectures)...");

  const char* const names[] = {"Gauche", "Centre", "Droit"};
  const LineTrackingSensor sensors[] = {
    LineTrackingSensor::LEFT, LineTrackingSensor::CENTER, LineTrackingSensor::RIGHT,
  };

  for (int i = 0; i < 10 && !stopRequested; i++) {
    Serial.printf("\nLecture %d:\n", i + 1);
    for (int s = 0; s < 3; s++) {
      int value = robot.readLineSensor(sensors[s]);
      const char* state = value == 0 ? "Ligne noire" : "Blanc";
      Serial.printf("  %s: %s (%d)\n", names[s], state, value);
    }
    pause(500);
  }
}

// Test du capteur ultrason
void testUltrasonic() {
  Serial.println("\nTest du capteur ultrason (10 mesures)...");

  for (int i = 0; i < 10 && !stopRequested; i++) {
    int distance = robot.readUltrasonic();
    Serial.printf("Distance %d: %d cm\n", i + 1, distance);
    pause(500);
  }
}

// Démonstration d'évitement d'obstacles
void demoObstacleAvoidance() {
  Serial.println("\nDémonstration évitement d'obstacles (20 secondes)...");
  Serial.println("Le robot avance et évite les obstacles");

  const int maxIterations = 40;  // Environ 20 secondes à 0.5s par itération

  for (int iterations = 0; iterations < maxIterations && !stopRequested; iterations++) {
    int distance = robot.readUltrasonic();
    Serial.printf("Distance: %d cm\n", distance);

    if (distance < 20 && distance > 0) {  // Obstacle détecté
      Serial.println("Obstacle! Reculer et tourner...");
      robot.moveBackward(40);
      pause(500);
      robot.turnRight(50);
      pause(800);
    } else {
      Serial.println("Voie libre, avancer...");
      robot.moveForward(40);
    }

    pause(500);
  }

  robot.stop();
  Serial.println("Démonstration terminée");
}

// Démonstration de suivi de ligne
void demoLineFollowing() {
  Serial.println("\nDémonstration suivi de ligne (20 secondes)...");
  Serial.println("Le robot suit une ligne noire");

  const int maxIterations = 200;  // environ 20 s, à 0,1 s par tour

  for (int iterations = 0; iterations < maxIterations && !stopRequested; iterations++) {
    int left = robot.readLineSensor(LineTrackingSensor::LEFT);
    int center = robot.readLineSensor(LineTrackingSensor::CENTER);
    int right = robot.readLineSensor(LineTrackingSensor::RIGHT);

    Serial.printf("Capteurs - G:%d C:%d D:%d\n", left, center, right);

    if (center == 0) {  // Ligne au centre
      Serial.println("Ligne au centre - Avancer");
      robot.moveForward(30);
    } else if (left == 0) {  // Ligne à gauche
      Serial.println("Ligne à gauche - Tourner à gauche");
      robot.turnLeft(25);
    } else if (right == 0) {  // Ligne à droite
      Serial.println("Ligne à droite - Tourner à droite");
      robot.turnRight(25);
    } else {  // Pas de ligne détectée
      Serial.println("Pas de ligne - Arrêt");
      robot.stop();
    }

    pause(100);
  }

  robot.stop();
  Serial.println("Démonstration terminée");
}

// Exécute tous les tests (sans les démos)
void runAllTests() {
  // Chaque test arrête les moteurs avant de rendre la main ; on vérifie en
  // plus entre deux tests que MENU n'a pas demandé l'arrêt.
  void (*const tests[])() = {
    testMotors, testMovements, testLeds, testServo, testLineTracking, testUltrasonic,
  };
  for (auto test : tests) {
    if (stopRequested) {
      break;
    }
    test();
    robot.stop();
  }
}

// Termine un test ou une démo : message si MENU l'a interrompu, puis
// nettoyage (le bloc finally de l'original).
void finish() {
  if (stopRequested) {
    Serial.println("\nInterruption par l'utilisateur");
  }
  // Toujours nettoyer à la fin
  robot.cleanup();
  Serial.println("\nNettoyage terminé");
  stopRequested = false;
  printMenu();
}

void printLine(char c, int count) {
  for (int i = 0; i < count; i++) {
    Serial.print(c);
  }
  Serial.println();
}

void printMenu() {
  Serial.println("\nEnvoyez un chiffre sur le port série pour lancer un test:");
  Serial.println("  1 : testMotors");
  Serial.println("  2 : testMovements");
  Serial.println("  3 : testLeds");
  Serial.println("  4 : testServo");
  Serial.println("  5 : testLineTracking");
  Serial.println("  6 : testUltrasonic");
  Serial.println("  7 : demoObstacleAvoidance");
  Serial.println("  8 : demoLineFollowing");
  Serial.println("  0 : runAllTests  # Tous les tests sauf démos");
  Serial.println("Appuyez sur MENU pour arrêter un test ou une démo");
}

void setup() {
  Serial.begin(115200);
  delay(200);

  pinMode(MENU_BUTTON, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(MENU_BUTTON), onMenuPressed, FALLING);

  Serial.println("=== Test complet du robot KS4034F ===\n");

  // Initialiser le robot
  robotFound = robot.begin();
  if (!robotFound) {
    Serial.println("Robot KS4034F introuvable (pas de réponse à l'adresse I2C 0x30)");
    return;
  }

  printMenu();
  Serial.println();
  printLine('=', 50);
  Serial.println("Exécution automatique: Tous les tests de base");
  printLine('=', 50);
  Serial.println();

  // Exécuter automatiquement tous les tests de base
  runAllTests();
  finish();
}

void loop() {
  if (!robotFound || !Serial.available()) {
    return;
  }

  char choice = Serial.read();
  stopRequested = false;  // un appui sur MENU entre deux tests ne compte pas
  switch (choice) {
    case '1': testMotors(); break;
    case '2': testMovements(); break;
    case '3': testLeds(); break;
    case '4': testServo(); break;
    case '5': testLineTracking(); break;
    case '6': testUltrasonic(); break;
    case '7': demoObstacleAvoidance(); break;
    case '8': demoLineFollowing(); break;
    case '0': runAllTests(); break;
    default: return;  // fin de ligne ou caractère inconnu
  }

  finish();
}
