// SPDX-License-Identifier: GPL-3.0-or-later
// Fake Magnet Sensor: magnets come at the times of the world.
#pragma once

#include <Arduino.h>

class JacdacMagnetSensor {
 public:
  bool isConnected() {
    search();
    for (const auto& period : World::unplugged)
      if (period.first <= World::now() && World::now() < period.second) return false;
    return true;
  }
  bool wasDetected() {
    search();
    const bool came = World::take(World::magnet);
    return isConnected() && came;
  }

 private:
  bool _searched = false;
  void search() {
    if (!_searched) {
      _searched = true;
      World::tick(World::searchMs);
    }
  }
};
