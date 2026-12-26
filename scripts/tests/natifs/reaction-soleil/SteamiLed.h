// SPDX-License-Identifier: GPL-3.0-or-later
// Fake LED: prints its changes.
#pragma once

#include <Arduino.h>

class SteamiLed {
 public:
  enum Color { RED, GREEN, BLUE };
  void on(Color color) {
    _lit = true;
    World::trace("led", color == GREEN ? "green" : "other");
    World::signal();
  }
  void off() {
    if (_lit) World::trace("led", "off");
    _lit = false;
  }

 private:
  bool _lit = false;
};
