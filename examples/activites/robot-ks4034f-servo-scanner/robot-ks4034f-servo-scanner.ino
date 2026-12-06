// Robot KS4034F : radar à ultrason. Le servo tourne le capteur de -90° à +90°
// (7 angles) ; le port série montre un histogramme des distances. Le robot
// pivote vers l'angle le plus dégagé puis avance 2 s ; si tout est à moins de
// 30 cm, il recule et tourne. Les LED du robot montrent la direction choisie.
// Portage du programme activites/robot-ks4034f-servo-scanner/main.py de
// micropython-steami-sample. Le pilote du robot (ks4034f.h, ks4034f.cpp) est
// recopié dans le dossier de chaque croquis du robot.
//
// Le bouton MENU de la carte arrête le robot (Ctrl+C dans l'original), à la
// fin du mouvement en cours.
// Différence avec l'original : en MicroPython, le servo sur P0 ne bouge pas
// (pas de timer PWM sur cette broche) ; ici il bouge (bibliothèque Servo du
// cœur STM32). En cas d'égalité, la première direction (la plus à gauche)
// est choisie. Le pivot est estimé au temps (1 s pour 90° à 50 %).

#include "ks4034f.h"

KS4034F robot;

// Paramètres de scan
const int SCAN_ANGLES[] = {-90, -60, -30, 0, 30, 60, 90};
const int SCAN_COUNT = sizeof SCAN_ANGLES / sizeof SCAN_ANGLES[0];
const int MIN_SAFE_DISTANCE = 30;  // cm

volatile bool stopRequested = false;
bool running = false;
int cycle = 0;

void onMenuPressed() {
  stopRequested = true;
}

void setLeds(LedState left, LedState right) {
  robot.setLed(LedCount::LEFT, left);
  robot.setLed(LedCount::RIGHT, right);
}

void printLine(char c, int count) {
  for (int i = 0; i < count; i++) {
    Serial.print(c);
  }
  Serial.println();
}

// Scanne l'environnement : distances[i] est la distance à SCAN_ANGLES[i].
void scanEnvironment(int distances[]) {
  Serial.println("\n--- Scan en cours ---");
  for (int i = 0; i < SCAN_COUNT; i++) {
    robot.setServoAngle(SCAN_ANGLES[i]);
    delay(300);  // Attendre que le servo se positionne

    distances[i] = robot.readUltrasonic();

    // Visualisation simple
    Serial.printf("  %4d°: %3dcm ", SCAN_ANGLES[i], distances[i]);
    printLine('=', min(distances[i] / 2, 50));
  }

  // Retour au centre
  robot.setServoAngle(0);
  delay(300);
}

// Trouve la direction la plus dégagée : renvoie son indice dans SCAN_ANGLES.
int findBestDirection(const int distances[]) {
  int best = 0;
  for (int i = 1; i < SCAN_COUNT; i++) {
    if (distances[i] > distances[best]) {
      best = i;
    }
  }
  Serial.printf("\nMeilleure direction: %d° (%dcm)\n", SCAN_ANGLES[best], distances[best]);
  return best;
}

// Tourne le robot vers l'angle cible.
void turnToAngle(int targetAngle) {
  unsigned long turnTime = abs(targetAngle) * 1000UL / 90;  // Proportion de 90°
  if (targetAngle < -10) {
    // Tourner à gauche
    Serial.printf("Tourner à gauche vers %d°\n", targetAngle);
    robot.turnLeft(50);
    delay(turnTime);
    robot.stop();

  } else if (targetAngle > 10) {
    // Tourner à droite
    Serial.printf("Tourner à droite vers %d°\n", targetAngle);
    robot.turnRight(50);
    delay(turnTime);
    robot.stop();

  } else {
    // Continuer tout droit
    Serial.println("Continuer tout droit");
  }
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

  Serial.println("Démonstration scanner ultrason");
  Serial.println("Le robot scanne son environnement et évite les obstacles");
  Serial.println("Appuyez sur MENU pour arrêter\n");

  // Clignoter les LEDs pour indiquer le démarrage
  for (int i = 0; i < 3; i++) {
    setLeds(LedState::ON, LedState::ON);
    delay(200);
    setLeds(LedState::OFF, LedState::OFF);
    delay(200);
  }

  running = true;
}

void loop() {
  if (!running) {
    return;
  }
  if (stopRequested) {
    Serial.println("\n\nArrêt demandé par l'utilisateur");
    // Retourner le servo au centre et tout éteindre
    robot.setServoAngle(0);
    setLeds(LedState::OFF, LedState::OFF);
    robot.cleanup();
    Serial.println("Robot arrêté proprement");
    running = false;
    return;
  }

  cycle++;
  Serial.println();
  printLine('=', 50);
  Serial.printf("Cycle %d\n", cycle);
  printLine('=', 50);

  // Scanner l'environnement
  int distances[SCAN_COUNT];
  scanEnvironment(distances);
  if (stopRequested) {
    return;  // arrêt demandé pendant le scan : ne pas repartir
  }

  // Trouver la meilleure direction
  int best = findBestDirection(distances);
  int bestAngle = SCAN_ANGLES[best];
  int bestDistance = distances[best];

  // Décider de l'action
  if (bestDistance < MIN_SAFE_DISTANCE) {
    // Tout est bloqué - reculer et rescanner
    Serial.printf("\nObstacles partout (< %dcm)\n", MIN_SAFE_DISTANCE);
    Serial.println("Action: Reculer et tourner");

    setLeds(LedState::ON, LedState::ON);

    robot.moveBackward(40);
    delay(1000);
    robot.turnRight(50);
    delay(1000);
    robot.stop();

    setLeds(LedState::OFF, LedState::OFF);

  } else {
    // Voie dégagée - tourner vers la meilleure direction et avancer
    Serial.printf("\nVoie dégagée à %d°\n", bestAngle);

    // Indiquer la direction avec les LEDs
    if (bestAngle < 0) {
      setLeds(LedState::ON, LedState::OFF);
    } else if (bestAngle > 0) {
      setLeds(LedState::OFF, LedState::ON);
    } else {
      setLeds(LedState::OFF, LedState::OFF);
    }

    // Tourner vers la meilleure direction
    turnToAngle(bestAngle);

    // Avancer
    Serial.println("Action: Avancer");
    robot.moveForward(40);
    delay(2000);
    robot.stop();

    setLeds(LedState::OFF, LedState::OFF);
  }

  delay(500);
}
