// SPDX-License-Identifier: GPL-3.0-or-later
// Fake screen: keeps the time and the texts of each page shown, the value with its unit.
#pragma once

#include <Arduino.h>

class SteamiScreen {
 public:
  static inline std::string pages;  // one line per page: time, then texts, separated by tabs

  bool begin() { return true; }
  int width() { return World::width; }
  void clear() { _page.clear(); }
  void title(const char* text) { add(text); }
  void value(const char* text, const char* unit = nullptr) {
    add(unit == nullptr ? std::string(text) : std::string(text) + " " + unit);
  }
  void subtitle(const char* l1, const char* l2 = nullptr) {
    add(l1);
    if (l2 != nullptr) add(l2);
  }
  void show() {
    World::tick(World::showBefore);
    pages += "page\t" + std::to_string(World::now()) + _page + "\n";
    World::tick(World::showAfter);
  }

 private:
  std::string _page;
  void add(const std::string& text) { _page += "\t" + text; }
};
