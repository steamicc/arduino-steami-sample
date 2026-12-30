// SPDX-License-Identifier: GPL-3.0-or-later
// Fake board: only the DAPLink bridge.
#pragma once

#include "World.h"

struct FakeBoard {
  SteamiDaplinkBridge bridge;
  SteamiDaplinkBridge* daplinkBridge() { return Disk::answers() ? &bridge : nullptr; }
};
inline FakeBoard Steami;
