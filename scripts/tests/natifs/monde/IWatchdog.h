// SPDX-License-Identifier: GPL-3.0-or-later
// Fake watchdog: reload() does nothing before begin(), as in the STM32 core.
#pragma once

#include <Arduino.h>

struct FakeWatchdog {
  bool enabled = false;
  void begin(uint32_t us) {
    enabled = true;
    set(us);
  }
  void set(uint32_t us) {
    if (!enabled || us > 32760000) abort();  // the real set() would wait for ever, or refuse
    World::call(&Hooks::watchdog, us);
  }
  void reload() {
    if (enabled) World::call(&Hooks::watchdog, 0U);
  }
  bool isReset(bool) { return false; }
};
inline FakeWatchdog IWatchdog;
