// SPDX-License-Identifier: GPL-3.0-or-later
// The fake core of ../faux, with a world that ends: delay() stops the program after limit_ms.
#pragma once

#include_next <Arduino.h>

#include <cstdlib>
#include <utility>
#include <vector>

// The world of one run, read from the standard input by programme.cpp. Times in ms.
struct World {
  // The time 0: millis() passes its limit (2^32) 20 s later, in every run.
  static constexpr uint64_t ZERO = (1ULL << 32) - 20000;
  static inline long limit = 60000;
  static inline int width = 240;      // of the screen, in px
  static inline long searchMs = 0;    // first search of the Jacdac bus
  static inline long showBefore = 0;  // duration of show(), before and after its date is taken
  static inline long showAfter = 0;
  static inline long writeMs = 0;
  static inline long periodMs = 200;  // between two measures of the distance sensor
  static inline bool chip = true;     // the distance sensor answers
  static inline bool neverReady = false;
  using Periods = std::vector<std::pair<long, long>>;
  static inline std::vector<long> magnet;
  static inline std::vector<long> presses[2];  // of A, of B; the start of a held period is one
  static inline Periods held[2];
  static inline Periods unplugged;
  static inline std::vector<int> distances;  // one per ms from 0, the last one stays

  static long now() { return static_cast<long>(static_cast<int64_t>(Clock::ms - ZERO)); }
  static void end();
  static void tick(long ms) {
    Clock::ms += ms;
    if (now() > limit) end();
  }
  // As a latch: several events since the last call count as one.
  static bool take(std::vector<long>& events) {
    const size_t before = events.size();
    events.erase(std::remove_if(events.begin(), events.end(), [](long t) { return t <= now(); }),
                 events.end());
    return events.size() < before;
  }
};

#define delay(ms) World::tick(ms)

struct Console : FakeSerial {
  void begin(long) {}
};
inline Console console;
#define Serial console
