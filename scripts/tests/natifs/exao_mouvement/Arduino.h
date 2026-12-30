// SPDX-License-Identifier: GPL-3.0-or-later
// Fake Arduino core of the ExAO motion sketches: the one of natifs/faux, with Serial.begin().
#pragma once

#include "../faux/Arduino.h"

struct FakeConsole {
  void begin(unsigned long) {}
  void println(const char* text) { Serial.println(text); }
  void flush() { Serial.flush(); }
};
inline FakeConsole console;
inline std::string& console_text() { return Serial.out; }
#define Serial console
