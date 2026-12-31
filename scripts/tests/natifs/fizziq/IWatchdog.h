// SPDX-License-Identifier: GPL-3.0-or-later
// Counts the time since the last reload(): the board would restart after the limit.
#pragma once

#include "Arduino.h"

struct FakeWatchdog {
  uint32_t limitMs = 0, last = 0, longest = 0;
  void begin(uint32_t us) {
    limitMs = us / 1000;
    last = millis();
  }
  void reload() {
    longest = max(longest, millis() - last);
    last = millis();
  }
};
inline FakeWatchdog IWatchdog;
