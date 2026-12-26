// SPDX-License-Identifier: GPL-3.0-or-later
// Fake buttons, with the D-PAD. As the real ones, the first call only takes the levels: a press
// made before it is lost.
#pragma once

#include "Monde.h"

enum class SteamiButton : uint8_t { NONE, A, B, MENU, UP, DOWN, LEFT, RIGHT };

class SteamiButtons {
 public:
  static inline bool pending[8] = {};
  static inline bool heldB = false;

  bool begin() { return true; }
  bool isPressed(SteamiButton button) {
    prime();
    return button == SteamiButton::B && heldB;
  }
  bool wasPressed(SteamiButton button) {
    prime();
    if (button == SteamiButton::A) World::readsOfA++;
    return std::exchange(pending[static_cast<int>(button)], false);
  }

 private:
  bool _primed = false;
  void prime() {
    if (!_primed) std::fill(std::begin(pending), std::end(pending), false);
    _primed = true;
  }
};
