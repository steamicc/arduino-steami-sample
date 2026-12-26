// SPDX-License-Identifier: GPL-3.0-or-later
// Fake accelerometer: each read takes 3 ms.
#pragma once

#include "World.h"

struct SteamiVector {
  float x, y, z;
};

class SteamiAccelerometer {
 public:
  bool begin() { return true; }
  SteamiVector read() {
    const int number = World::accelReads.size();
    World::accelReads.push_back(World::now());
    SteamiVector out = {0, 0, -1};
    for (const World::Force& force : World::forces) {
      if (World::now() < force.until) {
        out = {force.x, force.y, force.z};
        break;
      }
    }
    for (int k : World::missing)
      if (k == number) out = {NAN, NAN, NAN};
    if (number == World::slowRead) delay(World::slowMs);
    delay(3);
    return out;
  }
};
