// SPDX-License-Identifier: GPL-3.0-or-later
// The fake screen of ../faux, with its width.
#pragma once

#define SteamiScreen FakeScreen
#include "../faux/SteamiScreen.h"
#undef SteamiScreen

class SteamiScreen : public FakeScreen {
 public:
  static inline int panel = 240;  // pixels

  int width() const { return panel; }
};
