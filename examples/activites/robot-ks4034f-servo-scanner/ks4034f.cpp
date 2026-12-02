// Pilote du robot Keyestudio KS4034F : voir ks4034f.h.

#include "ks4034f.h"

#include <Wire.h>

// Registres (A, B) de chaque moteur, dans l'ordre de MotorPosition.
static const uint8_t MOTOR_REGISTERS[4][2] = {
  {0x03, 0x04},  // UPPER_LEFT : M2A, M2B
  {0x07, 0x08},  // LOWER_LEFT : M4A, M4B
  {0x01, 0x02},  // UPPER_RIGHT : M1A, M1B
  {0x05, 0x06},  // LOWER_RIGHT : M3A, M3B
};

// Attente maximale de l'écho, en microsecondes (35 ms, environ 6 m).
static const unsigned long ULTRASONIC_TIMEOUT_US = 35000;

KS4034F::KS4034F(uint32_t servoPin, uint32_t trigPin, uint32_t echoPin,
                 uint32_t lineLeftPin, uint32_t lineCenterPin, uint32_t lineRightPin)
  : servoPin(servoPin),
    trigPin(trigPin),
    echoPin(echoPin),
    linePins{lineLeftPin, lineCenterPin, lineRightPin} {}

bool KS4034F::begin() {
  Wire.begin();

  pinMode(servoPin, OUTPUT);
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  for (uint32_t pin : linePins) {
    pinMode(pin, INPUT);
  }

  Wire.beginTransmission(STC15_ADDRESS);
  bool found = Wire.endTransmission() == 0;
  if (found) {
    stop();
  }
  return found;
}

void KS4034F::i2cWrite(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(STC15_ADDRESS);
  Wire.write(reg);
  Wire.write(value);
  Wire.endTransmission();
}

void KS4034F::motor(MotorPosition position, MotorDirection direction, int speed) {
  // Convertir le pourcentage en valeur 0-255
  int speedValue = constrain(speed * 255 / 100, 0, 255);

  const uint8_t* regs = MOTOR_REGISTERS[static_cast<uint8_t>(position)];
  bool right = position == MotorPosition::UPPER_RIGHT || position == MotorPosition::LOWER_RIGHT;

  // Les moteurs droits (M1, M3) et gauches (M2, M4) sont montés en miroir.
  if ((direction == MotorDirection::FORWARD) == right) {
    i2cWrite(regs[0], speedValue);
    i2cWrite(regs[1], 0);
  } else {
    i2cWrite(regs[0], 0);
    i2cWrite(regs[1], speedValue);
  }
}

void KS4034F::stop() {
  for (uint8_t reg = 0x01; reg <= 0x08; reg++) {
    i2cWrite(reg, 0);
  }
}

void KS4034F::moveForward(int speed) {
  motor(MotorPosition::UPPER_LEFT, MotorDirection::FORWARD, speed);
  motor(MotorPosition::LOWER_LEFT, MotorDirection::FORWARD, speed);
  motor(MotorPosition::UPPER_RIGHT, MotorDirection::FORWARD, speed);
  motor(MotorPosition::LOWER_RIGHT, MotorDirection::FORWARD, speed);
}

void KS4034F::moveBackward(int speed) {
  motor(MotorPosition::UPPER_LEFT, MotorDirection::BACK, speed);
  motor(MotorPosition::LOWER_LEFT, MotorDirection::BACK, speed);
  motor(MotorPosition::UPPER_RIGHT, MotorDirection::BACK, speed);
  motor(MotorPosition::LOWER_RIGHT, MotorDirection::BACK, speed);
}

void KS4034F::turnLeft(int speed) {
  motor(MotorPosition::UPPER_LEFT, MotorDirection::BACK, speed);
  motor(MotorPosition::LOWER_LEFT, MotorDirection::BACK, speed);
  motor(MotorPosition::UPPER_RIGHT, MotorDirection::FORWARD, speed);
  motor(MotorPosition::LOWER_RIGHT, MotorDirection::FORWARD, speed);
}

void KS4034F::turnRight(int speed) {
  motor(MotorPosition::UPPER_LEFT, MotorDirection::FORWARD, speed);
  motor(MotorPosition::LOWER_LEFT, MotorDirection::FORWARD, speed);
  motor(MotorPosition::UPPER_RIGHT, MotorDirection::BACK, speed);
  motor(MotorPosition::LOWER_RIGHT, MotorDirection::BACK, speed);
}

void KS4034F::setLed(LedCount led, LedState state) {
  i2cWrite(static_cast<uint8_t>(led), static_cast<uint8_t>(state));
}

void KS4034F::setServoAngle(int angle) {
  angle = constrain(angle, -90, 90);
  // Servo standard : 1 ms (-90°) à 2 ms (+90°), une impulsion toutes les 20 ms
  int pulseUs = 1500 + angle * 500 / 90;
  if (servo.attached()) {
    servo.writeMicroseconds(pulseUs);
  } else {
    // Premier appel : le servo est branché avec la bonne impulsion.
    servo.attach(servoPin, pulseUs);
  }
}

int KS4034F::readLineSensor(LineTrackingSensor sensor) {
  return digitalRead(linePins[static_cast<uint8_t>(sensor)]);
}

int KS4034F::readUltrasonic() {
  // Envoyer une impulsion trigger
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  // Attendre que l'écho passe à HIGH
  unsigned long start = micros();
  while (digitalRead(echoPin) == LOW) {
    if (micros() - start > ULTRASONIC_TIMEOUT_US) {
      // Utiliser la dernière valeur valide si disponible
      return (lastUltrasonicTime + 29) / 58;
    }
  }

  // Attendre que l'écho passe à LOW
  unsigned long pulseStart = micros();
  while (digitalRead(echoPin) == HIGH) {
    if (micros() - pulseStart > ULTRASONIC_TIMEOUT_US) {
      return (lastUltrasonicTime + 29) / 58;
    }
  }
  unsigned long pulseDuration = micros() - pulseStart;

  // Sauvegarder pour la prochaine fois
  if (pulseDuration > 0) {
    lastUltrasonicTime = pulseDuration;
  }

  // Distance en cm (vitesse du son 343 m/s, aller et retour) : temps en µs / 58
  return (pulseDuration + 29) / 58;
}

void KS4034F::cleanup() {
  stop();
  if (servo.attached()) {
    servo.detach();
    // detach() coupe les impulsions sans toucher à la broche : si elle était
    // à l'état haut (milieu d'une impulsion), elle y resterait.
    digitalWrite(servoPin, LOW);
  }
}
