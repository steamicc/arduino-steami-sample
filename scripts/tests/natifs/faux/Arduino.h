// SPDX-License-Identifier: GPL-3.0-or-later
// Fake Arduino core: a virtual clock and a serial console kept in memory.
#pragma once

#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <algorithm>
#include <functional>
#include <string>

using std::max;
using std::min;

struct Clock {
  static inline uint64_t ms = 0;
  static inline uint32_t stepMs = 0;  // each delay() lasts at least this, to go faster
  static inline std::function<void()> onDelay;
};
inline uint32_t millis() { return static_cast<uint32_t>(Clock::ms); }  // wraps at 2^32
inline void delay(uint32_t ms) {
  Clock::ms += max(ms, Clock::stepMs);
  if (Clock::onDelay) Clock::onDelay();
}

struct FakeSerial {
  std::string out;
  static inline bool sending = false;  // a line may still be on its way to the DAPLink
  void begin(uint32_t) {}
  void println(const char* text) {
    out += std::string(text) + "\n";
    sending = true;
  }
  void flush() { sending = false; }
};
inline FakeSerial Serial;

// As the one of the STM32 core: NAN gives "0.0" (cores/arduino/avr/dtostrf.c).
inline char* dtostrf(double value, signed char, unsigned char decimals, char* text) {
  sprintf(text, "%.*f", decimals, isnan(value) ? 0.0 : value);
  return text;
}
