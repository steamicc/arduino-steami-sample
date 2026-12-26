// SPDX-License-Identifier: GPL-3.0-or-later
// Fake Env Sensor, Light Sensor and Magnet Sensor, on the world of Monde.h.
#pragma once

#include "Monde.h"

class JacdacEnvSensor {
 public:
  float temperature() {
    Clock::ms += World::readMs;
    return World::reading("env", "temperature");
  }
  float humidity() { return World::reading("env", "humidity"); }
};

class JacdacLightSensor {
 public:
  float lightLevel() {
    World::lightReads++;
    return World::reading("light", "light");
  }
};

// As the real one: a latch, so several passages between two calls count as one.
class JacdacMagnetSensor {
 public:
  bool isConnected() { return World::present.at("magnet"); }
  bool wasDetected() {
    const int64_t before = static_cast<int64_t>(_turns);
    if (isConnected()) _turns += World::speed * (Clock::ms - _asked) / 60000;
    _asked = Clock::ms;
    return static_cast<int64_t>(_turns) > before;
  }

 private:
  uint64_t _asked = World::start;
  double _turns = 0;
};
