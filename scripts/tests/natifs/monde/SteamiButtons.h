// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <Arduino.h>

enum class SteamiButton : uint8_t { NONE, A, B, MENU, UP, DOWN, LEFT, RIGHT };

class SteamiButtons {
 public:
  bool begin() { return true; }
  bool isPressed(SteamiButton button) {
    return World::call(&Hooks::held, static_cast<int>(button));
  }
  bool wasPressed(SteamiButton button) {
    return World::call(&Hooks::pressed, static_cast<int>(button));
  }
};
