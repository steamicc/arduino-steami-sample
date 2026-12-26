// SPDX-License-Identifier: GPL-3.0-or-later
// Fake Light Sensor: the first use searches the bus for 0.6 s.
#pragma once

#include <Arduino.h>

#include <functional>
#include <vector>

class JacdacLightSensor {
 public:
  static inline std::function<float()> light;  // percent now, NAN without the module
  static inline std::vector<uint64_t> reads;   // times of the readings

  float lightLevel() {
    if (reads.empty()) Clock::ms += 600;
    reads.push_back(Clock::ms);
    Clock::ms += 13;
    return light();
  }
};
