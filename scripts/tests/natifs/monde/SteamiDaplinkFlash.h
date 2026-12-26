// SPDX-License-Identifier: GPL-3.0-or-later
// Fake file of the DAPLink chip, kept by the test.
#pragma once

#include "SteamiDaplinkBridge.h"

class SteamiDaplinkFlash {
 public:
  explicit SteamiDaplinkFlash(SteamiDaplinkBridge&) {}
  bool setFilename(const char* name, const char* ext) {
    return World::call(&Hooks::file_name, (std::string(name) + "." + ext).c_str());
  }
  bool clearFlash() { return World::call(&Hooks::file_clear); }
  size_t write(const uint8_t* bytes, size_t length) {
    const std::string text(reinterpret_cast<const char*>(bytes), length);
    return World::call(&Hooks::file_write, text.c_str()) ? length : 0;
  }
  bool readSector(uint16_t sector, uint8_t* bytes) {
    return World::call(&Hooks::file_sector, static_cast<int>(sector), bytes);
  }
};
