// SPDX-License-Identifier: GPL-3.0-or-later
// Fake screen: prints the texts of each page shown, joined by '|'.
#pragma once

#include <Arduino.h>

class SteamiScreen {
 public:
  bool begin() { return true; }
  int width() { return World::width; }
  void clear() { _page.clear(); }
  void title(const char* text) { add(text); }
  void value(const char* text, const char* unit = nullptr) {
    add(unit == nullptr ? text : std::string(text) + " " + unit);
  }
  void subtitle(const char* line1, const char* line2 = nullptr) {
    add(line1);
    if (line2 != nullptr) add(line2);
  }
  void show() { World::trace("page", _page); }

 private:
  void add(const std::string& text) { _page += (_page.empty() ? "" : "|") + text; }
  std::string _page;
};
