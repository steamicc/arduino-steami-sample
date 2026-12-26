// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "SteamiBoard.h"

class SteamiDistance {
 public:
  bool begin() { return World::chip; }
  int read() { return World::chip ? Steami.distance.read() : -1; }
};
