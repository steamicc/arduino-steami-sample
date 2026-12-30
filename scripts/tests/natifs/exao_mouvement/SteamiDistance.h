// SPDX-License-Identifier: GPL-3.0-or-later
// Fake SteamiDistance, with the rules of the VL53L1X driver of STeaMi 0.111.0. The registers and the
// doubtful measures are tested in the library.
#pragma once

#include "World.h"

class SteamiDistance {
 public:
  bool setFast() {
    if (!World::sensor || !answers()) return false;
    World::fastCalls++;
    delay(43);  // the driver lets the measure in progress end
    World::taken = latest();
    _fast = true;
    return true;
  }

  // Waits for the next measure. -1: nothing seen, no answer, or no measure for 2 s.
  int read() {
    if (!World::sensor || !answers()) return -1;
    if (!_fast) delay(200);  // the normal mode is too slow for these sketches
    const uint32_t start = millis();
    while (latest() <= World::taken || World::in(World::stops)) {
      if (millis() - start >= 2000) return -1;
      delay(1);
      if (!answers()) return -1;
    }
    World::taken = latest();
    World::measures++;
    const size_t index = World::taken / World::PERIOD_MS;
    const int mm = index < World::distances.size() ? World::distances[index] : -1;
    return mm > 0 ? mm : -1;
  }

 private:
  // Time of the last measure finished.
  static uint64_t latest() { return World::now() / World::PERIOD_MS * World::PERIOD_MS; }

  static bool answers() {
    if (!World::in(World::silences)) return true;
    delay(World::silenceMs);
    World::taken = World::now();
    return false;
  }

  bool _fast = false;
};
