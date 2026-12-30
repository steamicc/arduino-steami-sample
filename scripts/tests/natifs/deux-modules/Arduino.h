// SPDX-License-Identifier: GPL-3.0-or-later
// The fake core of ../faux, plus String and a world that ends: delay() stops the program after
// `limit`. Used by the sketches that read two Jacdac modules of the same kind.
#pragma once

#include_next <Arduino.h>

#include <utility>
#include <vector>

// Arduino.h of the board defines it as a macro too.
#define constrain(x, low, high) ((x) < (low) ? (low) : ((x) > (high) ? (high) : (x)))

struct String : std::string {
  using std::string::string;
  String() = default;
  String(const std::string& text) : std::string(text) {}
};

// Periods [from, to[ and values from a time on. Times in ms since the power-up.
using Periods = std::vector<std::pair<long, long>>;
using Steps = std::vector<std::pair<long, float>>;

struct World {
  static inline long beforeWrap = 20000;  // millis() passes its limit (2^32) that long after 0
  static inline long limit = 60000;
  static inline int width = 240;   // of the screen, in px
  static inline long showMs = 0;   // duration of show()
  static inline long readMs = 0;   // of the reading of a module
  static inline long asleep = 0;   // longest time without a read of A
  static inline std::string trace;  // what happened, one line each: kind, time, then texts

  static uint64_t zero() { return (1ULL << 32) - beforeWrap; }
  static long now() { return static_cast<long>(static_cast<int64_t>(Clock::ms - zero())); }
  static void end();
  static void tick(long ms) {
    Clock::ms += ms;
    if (now() > limit) end();
  }
  static void log(const std::string& kind, const std::string& texts) {
    trace += kind + "\t" + std::to_string(now()) + "\t" + texts + "\n";
  }
  static bool in(const Periods& periods) {
    for (const auto& period : periods)
      if (period.first <= now() && now() < period.second) return true;
    return false;
  }
  static float at(const Steps& steps) {
    float value = NAN;
    for (const auto& step : steps)
      if (step.first <= now()) value = step.second;
    return value;
  }
};

#define delay(ms) World::tick(ms)

struct Console : FakeSerial {
  void begin(long) {}
};
inline Console console;
#define Serial console
