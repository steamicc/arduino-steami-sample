// SPDX-License-Identifier: GPL-3.0-or-later
// Fake screen: keeps the texts of each page shown.
#pragma once

#include <functional>
#include <string>
#include <vector>

typedef std::vector<std::string> Texts;

class SteamiScreen {
 public:
  std::vector<Texts> shown;
  std::function<void()> onShow;  // called after each show()
  std::string unit;              // of the last value() since clear()
  int size = 240;                // 128 for the screen of the V1a and V1b

  bool begin() { return true; }
  int width() { return size; }
  void clear() {
    _page.clear();
    unit.clear();
  }
  void title(const char* text) { _page.push_back(text); }
  void value(const char* text, const char* u = nullptr) {
    _page.push_back(text);
    unit = u == nullptr ? "" : u;
  }
  void subtitle(const char* l1, const char* l2 = nullptr) {
    _page.push_back(l1);
    if (l2 != nullptr) _page.push_back(l2);
  }
  void show() {
    shown.push_back(_page);
    if (onShow) onShow();
  }

  bool said(const std::string& text) const {
    for (const Texts& page : shown)
      for (const std::string& t : page)
        if (t == text) return true;
    return false;
  }
  bool lastSays(const std::string& text) const {
    for (const std::string& t : shown.back())
      if (t == text) return true;
    return false;
  }

 private:
  Texts _page;
};
