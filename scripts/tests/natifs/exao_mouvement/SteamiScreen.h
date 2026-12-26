// SPDX-License-Identifier: GPL-3.0-or-later
// Fake screen: keeps the texts of each page shown.
#pragma once

#include "World.h"

typedef std::vector<std::string> Page;
inline std::vector<Page> pages;

enum class SteamiAt { CENTER };
enum SteamiRgb { STEAMI_WHITE };

class SteamiScreen {
 public:
  bool begin() { return true; }
  int width() { return World::width; }
  void clear() { _page.clear(); }
  void title(const char* text) { _page.push_back(text); }
  void value(const char* text, const char* unit = nullptr, SteamiAt = SteamiAt::CENTER,
             const char* = nullptr, SteamiRgb = STEAMI_WHITE, int = 2, int yOffset = 0) {
    World::shift = yOffset;
    _page.push_back(unit != nullptr ? std::string(text) + " " + unit : text);
  }
  void subtitle(const char* l1, const char* l2 = nullptr, const char* l3 = nullptr) {
    for (const char* line : {l1, l2, l3}) {
      if (line == nullptr) break;  // as the real one: the list ends there
      _page.push_back(line);
    }
  }
  void show() {
    delay(World::screenMs);
    pages.push_back(_page);
  }

 private:
  Page _page;
};
