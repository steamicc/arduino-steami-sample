// Pilote du robot Keyestudio KS4034F (voiture 4 roues pour micro:bit) branché
// sur le connecteur de la carte STeaMi.
// Portage du module robot/KS4034F/ks4034f.py de micropython-steami-sample,
// écrit en s'inspirant de la bibliothèque MakeCode de Keyestudio, citée en
// référence (ce n'en est pas un portage). Le même fichier
// est recopié dans le dossier de chaque croquis du robot (un croquis Arduino
// ne compile que son propre dossier).
//
// Matériel :
// - moteurs et LED du robot : contrôleur STC15 à l'adresse 0x30 sur l'I2C
//   externe du connecteur (Wire, l'I2C3, comme I2C(3) en MicroPython) ;
// - servo de la tourelle sur P0, comme le code MicroPython (la documentation
//   MakeCode parle de P14 : à vérifier sur le robot) ;
// - capteur à ultrason : TRIG sur P15, ECHO sur P16 ;
// - capteurs de suivi de ligne sur P3 (gauche), P4 (centre) et P10 (droite).
//
// Écarts avec le module MicroPython :
// - begin() fait ce que faisait le constructeur (un objet global est construit
//   avant l'initialisation de la carte), arrête les moteurs (le STC15 garde la
//   dernière consigne après un reset de la carte) et dit si le STC15 répond ;
// - le servo passe par la bibliothèque Servo du cœur STM32, qui marche sur
//   toutes les broches : en MicroPython, P0 (PC4) n'a pas de canal de timer et
//   le servo ne bouge pas. La largeur d'impulsion n'est plus arrondie à un
//   pourcentage entier (1000 à 2000 µs pour -90° à +90°) ;
// - LedState::ON vaut 255 : la valeur 4095 de MicroPython est écrite sur un
//   octet, donc tronquée à 255.

#ifndef KS4034F_H
#define KS4034F_H

#include <Arduino.h>
#include <Servo.h>

// Constantes nommées comme dans le module MicroPython :
// MotorPosition::UPPER_LEFT, LedState::ON...

// Position des moteurs sur le robot.
enum class MotorPosition : uint8_t {
  UPPER_LEFT = 0,
  LOWER_LEFT = 1,
  UPPER_RIGHT = 2,
  LOWER_RIGHT = 3,
};

// Direction de rotation des moteurs.
enum class MotorDirection : uint8_t {
  FORWARD = 0,
  BACK = 1,
};

// Position des capteurs de suivi de ligne.
enum class LineTrackingSensor : uint8_t {
  LEFT = 0,
  CENTER = 1,
  RIGHT = 2,
};

// Registres des deux LED du robot.
enum class LedCount : uint8_t {
  LEFT = 0x09,
  RIGHT = 0x0A,
};

// États des LED.
enum class LedState : uint8_t {
  OFF = 0,
  ON = 255,
};

class KS4034F {
 public:
  static const uint8_t STC15_ADDRESS = 0x30;  // adresse I2C du contrôleur

  KS4034F(uint32_t servoPin = P0, uint32_t trigPin = P15, uint32_t echoPin = P16,
          uint32_t lineLeftPin = P3, uint32_t lineCenterPin = P4, uint32_t lineRightPin = P10);

  // Prépare l'I2C et les broches, arrête les moteurs. Renvoie false si le
  // contrôleur STC15 ne répond pas (robot absent ou éteint).
  bool begin();

  // Un moteur, vitesse en pourcentage (0 à 100).
  void motor(MotorPosition position, MotorDirection direction, int speed);
  // Arrête les 4 moteurs.
  void stop();

  void moveForward(int speed);
  void moveBackward(int speed);
  void turnLeft(int speed);   // rotation sur place
  void turnRight(int speed);  // rotation sur place

  void setLed(LedCount led, LedState state);

  // Angle du servo, de -90 à 90 degrés.
  void setServoAngle(int angle);

  // 0 si la ligne noire est détectée, 1 sinon.
  int readLineSensor(LineTrackingSensor sensor);

  // Distance en centimètres. Sans écho, renvoie la dernière mesure valide,
  // ou 0 s'il n'y en a jamais eu (comme le module MicroPython).
  int readUltrasonic();

  // Arrête les moteurs et libère le servo.
  void cleanup();

 private:
  void i2cWrite(uint8_t reg, uint8_t value);

  uint32_t servoPin;
  uint32_t trigPin;
  uint32_t echoPin;
  uint32_t linePins[3];
  Servo servo;
  unsigned long lastUltrasonicTime = 0;
};

#endif
