// SPDX-License-Identifier: GPL-3.0-or-later
// Fake Arduino core of the end of game tests: the one of ../faux, plus what these sketches use.
#pragma once

#include_next <Arduino.h>

const int SPEAKER = 0;
inline void tone(int, unsigned int, unsigned long = 0) {}
inline uint32_t micros() { return millis() * 1000; }
inline void randomSeed(unsigned long) {}
// The lowest of all: the code 0 0 0, and the red quarter in the sequence of the simon game.
inline long random(long) { return 0; }
inline long random(long low, long) { return low; }

// The player: turns and presses the knob, and looks at the screen (see programme.cpp).
struct Player {
  static inline bool plugged = true;
  static inline int step = 0;          // clicks turned between two readings
  static inline bool presses = false;  // while playing
  static inline bool turned = false;   // since the last press
  static inline bool pressNow = false;
  static inline int clicks = 0;
  static inline bool ended = false;  // the screen shows the end of a game
  static inline std::function<void(const std::string&)> onPage;
};
