// SPDX-License-Identifier: GPL-3.0-or-later
// Fake screen: gives the texts of each page to the test, the value with its unit.
#pragma once

#include <Arduino.h>

enum class SteamiAt { CENTER };
constexpr int STEAMI_WHITE = 0;

class SteamiScreen {
 public:
  bool begin() { return true; }
  void clear() { _page.clear(); }
  void title(const char* text) { _page = text; }
  int width() { return World::call(&Hooks::width); }
  void value(const char* text, const char* unit, SteamiAt, const char*, int, int, int yOffset) {
    if (yOffset != (width() < 200 ? -10 : 0)) abort();  // the unit would touch the details
    value(text, unit);
  }
  void value(const char* text, const char* unit = nullptr) {
    add(unit == nullptr ? std::string(text) : std::string(text) + " " + unit);
  }
  void subtitle(const char* l1, const char* l2 = nullptr, const char* l3 = nullptr) {
    for (const char* line : {l1, l2, l3}) {
      if (line == nullptr) break;  // as the real one
      add(line);
    }
  }
  void show() { World::call(&Hooks::page, _page.c_str()); }

 private:
  std::string _page;
  void add(const std::string& text) { _page += "\t" + text; }
};
