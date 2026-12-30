// SPDX-License-Identifier: GPL-3.0-or-later
// Fake SteamiDaplinkFlash, on the fake disk.
#pragma once

#include "SteamiDaplinkBridge.h"

class SteamiDaplinkFlash {
 public:
  explicit SteamiDaplinkFlash(SteamiDaplinkBridge&) {
    if (FakeSerial::sending) Disk::overlaps++;
  }

  bool setFilename(const char* name, const char* ext) {
    if (Disk::nameRefused || !Disk::answers()) return false;
    Disk::name = std::string(name) + "." + ext;
    return true;
  }

  bool clearFlash() {
    Disk::clears++;
    if (Disk::onClear) Disk::onClear();
    if (!Disk::clearWorks || !Disk::answers()) return false;
    Disk::data.clear();
    return true;
  }

  size_t write(const uint8_t* bytes, size_t length) {
    Clock::ms += Disk::writeMs;
    if (Disk::onWrite) Disk::onWrite();
    if (!Disk::answers() || Disk::writesLeft == 0) return 0;
    if (Disk::writesLeft > 0) Disk::writesLeft--;
    const std::string text(reinterpret_cast<const char*>(bytes), length);
    Disk::data += text;
    Disk::writes.push_back(text.substr(0, length - 1));
    return length;
  }

  bool readSector(uint16_t sector, uint8_t* buffer) {
    Disk::reads.push_back(sector);
    const int number = Disk::reads.size();
    if (number == Disk::muteAt) Disk::muteUntil = Clock::ms + Disk::muteMs;
    if (Disk::onRead) Disk::onRead(number);
    Clock::ms += Disk::sectorMs;
    if (!Disk::answers() || Disk::errors.count(number) != 0 || sector >= 32752) return false;
    memset(buffer, 0xFF, 256);
    const size_t start = sector * 256;
    if (start < Disk::data.size()) {
      memcpy(buffer, Disk::data.data() + start, min<size_t>(256, Disk::data.size() - start));
    }
    return true;
  }
};
