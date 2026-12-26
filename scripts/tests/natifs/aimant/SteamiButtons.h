// SPDX-License-Identifier: GPL-3.0-or-later
// Fake buttons: A and B are pressed at the times of the world, or held during its periods. As the
// real ones (STeaMi 0.81.0), the first call only takes the levels: a button already held then, or
// pressed before, is not a press. wasPressed() takes 1 ms.
#pragma once

#include <Arduino.h>

enum class SteamiButton { A, B };

class SteamiButtons {
 public:
  bool begin() { return true; }
  bool isPressed(SteamiButton button) {
    prime();
    for (const auto& period : World::held[static_cast<int>(button)])
      if (period.first <= World::now() && World::now() < period.second) return true;
    return false;
  }
  bool wasPressed(SteamiButton button) {
    World::tick(1);
    prime();
    return World::take(World::presses[static_cast<int>(button)]);
  }

 private:
  bool _primed = false;
  void prime() {
    if (_primed) return;
    _primed = true;
    for (auto& presses : World::presses) World::take(presses);
  }
};
