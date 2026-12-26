// SPDX-License-Identifier: GPL-3.0-or-later
// Fake buttons: A is pressed at the times of World::presses, B never.
#pragma once

#include "World.h"

enum class SteamiButton { A, B };

class SteamiButtons {
 public:
  bool begin() { return true; }
  bool isPressed(SteamiButton) { return false; }
  bool wasPressed(SteamiButton button) {
    bool pressed = false;
    std::vector<uint64_t>& presses = World::presses;
    while (button == SteamiButton::A && !presses.empty() && presses.front() <= World::now()) {
      presses.erase(presses.begin());
      pressed = true;
    }
    return pressed;
  }
};
