// SPDX-License-Identifier: GPL-3.0-or-later
// Fake Arduino core whose world is in Python (../../exao_monde.py): each call goes to a function of
// the test. A run ends when the test sets World::over.
#pragma once

#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <algorithm>
#include <string>

using std::max;
using std::min;
#define constrain(x, low, high) ((x) < (low) ? (low) : ((x) > (high) ? (high) : (x)))

// The functions of the test, in the order of HOOKS in exao_monde.py.
struct Hooks {
  uint32_t (*millis)();
  void (*advance)(uint32_t ms);
  int (*pressed)(int button);
  int (*held)(int button);
  int (*pin_low)();
  int (*width)();  // of the screen, in px
  void (*page)(const char* texts);
  void (*print)(const char* text);
  int (*file_name)(const char* name);
  int (*file_write)(const char* text);
  int (*file_clear)();
  int (*file_sector)(int number, uint8_t* bytes);
  double (*light)();
  double (*moisture)();
  int (*set_fast)();
  int (*distance)();
  int (*relay_known)();
  void (*relay_order)(int closed);
  int (*relay_state)();  // 1: closed, 0: open, -1: no answer
  void (*watchdog)(uint32_t us);  // 0: reload
};

struct End {};

struct World {
  static inline const Hooks* hooks = nullptr;
  static inline const volatile int* over = nullptr;
  template <typename R, typename... A, typename... B>
  static R call(R (*Hooks::*hook)(A...), B... values) {
    if constexpr (std::is_void_v<R>) {
      (hooks->*hook)(values...);
      if (*over) throw End{};
    } else {
      const R result = (hooks->*hook)(values...);
      if (*over) throw End{};
      return result;
    }
  }
};

inline uint32_t millis() { return World::call(&Hooks::millis); }
inline void delay(uint32_t ms) { World::call(&Hooks::advance, ms); }

constexpr int LOW = 0;
constexpr int HIGH = 1;
constexpr uint32_t A_BUTTON = 7;
inline int digitalRead(uint32_t pin) {
  if (pin != A_BUTTON) abort();
  return World::call(&Hooks::pin_low) ? LOW : HIGH;
}

class String : public std::string {
 public:
  using std::string::string;
};

struct FakeSerial {
  void begin(long) {}
  void println(const char* text) { World::call(&Hooks::print, text); }
  void flush() {}
};
inline FakeSerial Serial;

// As the one of the STM32 core: NAN gives "0.0" (cores/arduino/avr/dtostrf.c).
inline char* dtostrf(double value, signed char, unsigned char decimals, char* text) {
  sprintf(text, "%.*f", decimals, isnan(value) ? 0.0 : value);
  return text;
}
