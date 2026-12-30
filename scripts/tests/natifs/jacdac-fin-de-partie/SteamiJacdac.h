// SPDX-License-Identifier: GPL-3.0-or-later
// Fake modules: the knob is in the hands of the player, the others are always there.
#pragma once

#include <Arduino.h>

class JacdacRotaryButton {
 public:
  bool isConnected() { return Player::plugged; }
  float position() {
    if (!Player::plugged) return NAN;
    Player::turned = true;
    return static_cast<float>(Player::clicks += Player::step);
  }
  bool wasPressed() {
    const bool turned = Player::turned;
    Player::turned = false;
    if (!Player::plugged) return false;
    return Player::pressNow || (turned && Player::presses && !Player::ended);
  }
};

class JacdacMagnetSensor {
 public:
  bool isConnected() { return true; }
  bool wasDetected() { return true; }
};

class JacdacRgbRing {
 public:
  bool isConnected() { return true; }
  void setPixel(int, int, int, int) {}
  void fill(int, int, int) {}
  void show() {}
};
