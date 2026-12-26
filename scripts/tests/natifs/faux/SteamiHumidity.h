// SPDX-License-Identifier: GPL-3.0-or-later
// Fake hygrometer.
#pragma once

#include <Arduino.h>

#include "SteamiBoard.h"

class SteamiHumidity {
 public:
  float read() { return Air::present ? Air::humidity : NAN; }
};
