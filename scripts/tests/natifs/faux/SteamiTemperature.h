// SPDX-License-Identifier: GPL-3.0-or-later
// Fake thermometer: the first begin() applies the offset of the config zone, once.
#pragma once

#include <Arduino.h>

#include "SteamiBoard.h"

class SteamiTemperature {
 public:
  bool begin() {
    if (!_begun && Air::present) Air::applied = Air::stored;
    _begun = true;
    return Air::present;
  }
  const char* chip() const { return _begun && Air::present ? steamiChipName(Air::chip) : ""; }
  float read() {
    begin();
    return Air::present ? Air::temperature + Air::applied : NAN;
  }

 private:
  bool _begun = false;
};
