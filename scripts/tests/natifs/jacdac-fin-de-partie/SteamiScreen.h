// SPDX-License-Identifier: GPL-3.0-or-later
// Fake screen: gives the texts of each page shown, joined by '|', to the player.
#pragma once

#include <Arduino.h>

struct SteamiRgb {};
const SteamiRgb STEAMI_GREEN, STEAMI_LIGHT, STEAMI_RED, STEAMI_WHITE, STEAMI_YELLOW;
enum class SteamiAt { CENTER };
enum class SteamiFace { HAPPY };

class SteamiScreen {
 public:
  bool begin() { return true; }
  int width() const { return 240; }
  void clear() { _page.clear(); }
  void title(const char* text) { add(text); }
  void subtitle(const char* line, SteamiRgb) { add(line); }
  void subtitle(const char* line1, const char* line2, SteamiRgb) {
    add(line1);
    add(line2);
  }
  void text(const char* text, SteamiAt, SteamiRgb, int) { add(text); }
  void value(int number, const char*, SteamiAt, const char* label, SteamiRgb) {
    add(label);
    add(std::to_string(number));
  }
  void gauge(float, float, float, SteamiRgb) {}
  void face(SteamiFace, SteamiRgb) { add("happy"); }
  void show() { Player::onPage(_page); }

 private:
  void add(const std::string& text) { _page += (_page.empty() ? "" : "|") + text; }
  std::string _page;
};
