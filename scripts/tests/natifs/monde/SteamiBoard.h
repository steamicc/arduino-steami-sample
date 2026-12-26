// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "SteamiDaplinkBridge.h"

struct FakeBoard {
  SteamiDaplinkBridge bridge;
  SteamiDaplinkBridge* daplinkBridge() { return &bridge; }
};
inline FakeBoard Steami;
