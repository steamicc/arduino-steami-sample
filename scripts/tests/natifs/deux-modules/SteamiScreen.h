// SPDX-License-Identifier: GPL-3.0-or-later
// Fake screen: keeps the time and the texts of each page shown, the value with its label and unit.
#pragma once

#include <Arduino.h>

enum class SteamiAt : uint8_t { CENTER };

class SteamiScreen {
 public:
  bool begin() { return true; }
  int width() { return World::width; }
  void clear() { _page.clear(); }
  void title(const char* text) { add(text); }
  void value(const char* text, const char* unit = nullptr, SteamiAt = SteamiAt::CENTER,
             const char* label = nullptr) {
    add((label != nullptr ? std::string(label) + " " : "") + text +
        (unit != nullptr ? std::string(" ") + unit : ""));
  }
  void subtitle(const char* l1, const char* l2 = nullptr, const char* l3 = nullptr) {
    for (const char* line : {l1, l2, l3}) {
      if (line == nullptr) return;
      add(line);
    }
  }
  void show() {
    World::log("page", _page);
    World::tick(World::showMs);
  }

 private:
  std::string _page;
  void add(const std::string& text) { _page += (_page.empty() ? "" : "\t") + text; }
};
