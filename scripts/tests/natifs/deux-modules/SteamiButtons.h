// SPDX-License-Identifier: GPL-3.0-or-later
// Fake buttons, pressed at the times of the world. As with the real ones, the first call only takes
// the levels (a press made before it is lost) and several presses since the last call give one.
#pragma once

#include <Arduino.h>

enum class SteamiButton : uint8_t { NONE, A, B, MENU, UP, DOWN, LEFT, RIGHT };

class SteamiButtons {
 public:
  static inline std::vector<long> presses[8];
  static inline Periods heldB;

  bool begin() { return true; }
  bool isPressed(SteamiButton button) {
    prime();
    return button == SteamiButton::B && World::in(heldB);
  }
  bool wasPressed(SteamiButton button) {
    prime();
    if (button == SteamiButton::A) {
      if (_readAt >= 0) World::asleep = max(World::asleep, World::now() - _readAt);
      _readAt = World::now();
    }
    return take(button);
  }

 private:
  bool _primed = false;
  long _readAt = -1;

  static bool take(SteamiButton button) {
    std::vector<long>& times = presses[static_cast<int>(button)];
    const size_t before = times.size();
    times.erase(std::remove_if(times.begin(), times.end(),
                               [](long t) { return t <= World::now(); }),
                times.end());
    return times.size() < before;
  }
  void prime() {
    if (_primed) return;
    _primed = true;
    for (int i = 0; i < 8; i++) take(static_cast<SteamiButton>(i));
  }
};
