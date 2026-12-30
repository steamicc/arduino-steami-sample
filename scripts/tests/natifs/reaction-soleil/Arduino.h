// SPDX-License-Identifier: GPL-3.0-or-later
// Fake Arduino core of the temps-reaction and ensoleillement tests: the one of ../faux, plus what
// these two sketches use. Everything that happens is printed, with its time (see monde.cpp).
#pragma once

#define Serial BaseSerial
#include_next <Arduino.h>
#undef Serial

#include <iostream>

struct World {
  static inline uint64_t start = (1ULL << 32) - 5000;  // millis() wraps early in every run
  static inline int width = 240;                       // of the screen, in px
  static inline void (*signal)() = nullptr;            // a tone or the LED has just started
  static inline long (*trial)(long low, long high) = nullptr;  // random() is called

  static long long now() { return static_cast<long long>(Clock::ms - start); }
  // One line of the trace: "KIND TIME TEXT".
  static void trace(const char* kind, const std::string& text) {
    std::cout << kind << " " << now() << " " << text << "\n";
  }
};

struct Console {
  void begin(unsigned long) {}
  void println(const char* text) { World::trace("serial", text); }
  void flush() {}
};
inline Console Serial;

inline uint32_t micros() { return static_cast<uint32_t>(Clock::ms * 1000); }
inline void randomSeed(unsigned long seed) { World::trace("seed", std::to_string(seed)); }
inline long random(long low, long high) { return World::trial(low, high); }

const int SPEAKER = 0;
inline void tone(int, unsigned int frequency, unsigned long ms) {
  World::trace("tone", std::to_string(frequency) + " " + std::to_string(ms));
  World::signal();
}
