// SPDX-License-Identifier: GPL-3.0-or-later
// Fake board: the DAPLink bridge and the distance sensor.
#pragma once

#include <Arduino.h>

#include "SteamiDaplinkBridge.h"

class SteamiVL53L1X {
 public:
  static inline long taken = 0;
  static inline int blockedReads = 0;

  bool dataReady() { return !World::neverReady && World::now() - taken >= World::periodMs; }
  int read() {
    if (!dataReady()) {
      blockedReads++;
      delay(200);
    }
    taken = World::now();
    const size_t at = std::max(0L, taken);
    return at < World::distances.size() ? World::distances[at] : World::distances.back();
  }
};

struct FakeBoard {
  SteamiDaplinkBridge bridge;
  SteamiVL53L1X distance;
  SteamiDaplinkBridge* daplinkBridge() { return Disk::answers() ? &bridge : nullptr; }
  SteamiVL53L1X* vl53l1x() { return World::chip ? &distance : nullptr; }
};
inline FakeBoard Steami;
