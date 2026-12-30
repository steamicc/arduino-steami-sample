// SPDX-License-Identifier: GPL-3.0-or-later
// The distance sensor, played by the world of ../../exao_monde.py.
#pragma once

#include <Arduino.h>

class SteamiDistance {
 public:
  bool setFast() { return World::call(&Hooks::set_fast); }
  int read() { return World::call(&Hooks::distance); }
};
