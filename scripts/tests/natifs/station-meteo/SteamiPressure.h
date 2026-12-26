// SPDX-License-Identifier: GPL-3.0-or-later
// Fake barometer, on the world of Monde.h.
#pragma once

#include "Monde.h"

class SteamiPressure {
 public:
  float read() { return World::reading("pressure", "pressure"); }
};
