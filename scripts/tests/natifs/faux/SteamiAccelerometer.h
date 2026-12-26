// SPDX-License-Identifier: GPL-3.0-or-later
// Fake accelerometer.
#pragma once

#include <Arduino.h>

#include <functional>

class SteamiAccelerometer {
 public:
  static inline std::function<float()> norm;  // length of the acceleration now, in g

  bool begin() { return !isnan(norm()); }
  float strength() {
    Clock::ms += 2;
    return norm();
  }
};
