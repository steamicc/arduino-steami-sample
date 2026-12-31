// SPDX-License-Identifier: GPL-3.0-or-later
// The little of the Arduino core that the FizziQ sketch uses.
#pragma once

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <functional>
#include <string>

using std::max;
using std::min;

inline uint32_t clockMs = 0;
inline std::function<void()> onDelay;
inline uint32_t millis() { return clockMs; }
inline void delay(uint32_t ms) {
  clockMs += ms;
  if (onDelay) onDelay();
}

struct FakeSerial {
  std::string out;
  void begin(uint32_t) {}
  void print(const char* text) { out += text; }
  void print(char c) { out += c; }
  void print(int n) { out += std::to_string(n); }
  void print(float value, int decimals) {
    char text[32];
    snprintf(text, sizeof(text), "%.*f", decimals, value);
    out += text;
  }
  void println() { out += "\n"; }
  void println(const char* text) { out += std::string(text) + "\n"; }
  void println(uint32_t n) { out += std::to_string(n) + "\n"; }
};
inline FakeSerial Serial;
