// SPDX-License-Identifier: GPL-3.0-or-later
// The sensors, the screen and the buttons of the board.
#pragma once

#include <map>
#include <utility>
#include <vector>

#include "Arduino.h"

struct FakeBoard {
  void (*logger)(const char*) = nullptr;
  void setLogger(void (*log)(const char*)) { logger = log; }
};
inline FakeBoard Steami;

struct Sensors {
  static inline bool humidity = true;
  static inline int distance = 250;
};
struct SteamiDistance {
  bool begin() { return true; }
  int read() { return Sensors::distance; }
};
struct SteamiAccelerometer {
  bool begin() { return true; }
  float strength() { return 1; }
};
struct SteamiTemperature {
  bool begin() { return true; }
  float read() { return 21; }
};
struct SteamiHumidity {
  bool begin() {
    if (!Sensors::humidity) Steami.logger("[STeaMi] Humidity: no answer (E10)");
    return Sensors::humidity;
  }
  float read() { return 45; }
};
struct SteamiPressure {
  bool begin() { return true; }
  float read() { return 1013; }
};

enum SteamiRgb { STEAMI_WHITE, STEAMI_GRAY, STEAMI_GREEN, STEAMI_RED };

struct SteamiScreen {
  std::string page, shown;
  bool begin() {
    Steami.logger("[STeaMi] Board V1c (detected: BME280 at 0x76)");
    return true;
  }
  int width() { return 240; }
  int textWidth(const char* text) {
    int n = 0;
    for (; *text != '\0'; text++) n += (*text & 0xC0) != 0x80;
    return 8 * n;
  }
  void clear() { page.clear(); }
  void title(const char* text, SteamiRgb) { page = text; }
  void text(const char* text, int, int, SteamiRgb color) {
    page += std::string(color == STEAMI_WHITE ? "|>" : "|") + text;
  }
  void show() { shown = page; }
};

enum class SteamiButton { A, UP, DOWN };
struct SteamiButtons {
  std::map<SteamiButton, int> presses;
  bool begin() { return true; }
  uint8_t getPresses(SteamiButton button) { return std::exchange(presses[button], 0); }
  bool wasPressed(SteamiButton button) { return getPresses(button) > 0; }
};
