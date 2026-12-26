// SPDX-License-Identifier: GPL-3.0-or-later
// Fake Light Sensor: a constant level, and NAN while it is unplugged.
#pragma once

#include <Arduino.h>

#include <utility>
#include <vector>

class JacdacLightSensor {
 public:
  static inline float level = 50;
  static inline std::vector<std::pair<long long, long long>> dark;  // no answer: [from, to[
  static inline uint32_t readMs = 0;

  float lightLevel() {
    World::trace("read", "");
    Clock::ms += readMs;
    for (const auto& span : dark)
      if (span.first <= World::now() && World::now() < span.second) return NAN;
    return level;
  }
};
