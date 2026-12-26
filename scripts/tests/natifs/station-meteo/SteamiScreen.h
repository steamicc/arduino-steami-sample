// SPDX-License-Identifier: GPL-3.0-or-later
// Fake screen: writes the time and the texts of each page shown, the value with its unit.
#pragma once

#include "Monde.h"

class SteamiScreen {
 public:
  bool begin() { return true; }
  int32_t width() const { return World::width; }
  void clear() { _page.clear(); }
  void title(const char* text) { add(text); }
  void value(const char* text, const char* unit = nullptr) {
    add(unit != nullptr ? std::string(text) + " " + unit : text);
  }
  void subtitle(const char* l1, const char* l2 = nullptr) {
    add(l1);
    if (l2 != nullptr) add(l2);
  }
  void show() {
    Clock::ms += World::showMs;
    World::trace += std::to_string(World::now()) + _page + "\n";
  }

 private:
  std::string _page;
  void add(const std::string& text) { _page += "\t" + text; }
};
