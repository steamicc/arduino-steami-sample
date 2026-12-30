// SPDX-License-Identifier: GPL-3.0-or-later
// Fake DAPLink bridge and fake USB disk (the file of the DAPLink chip).
#pragma once

#include <Arduino.h>

#include <functional>
#include <set>
#include <string>
#include <vector>

struct Disk {
  static inline std::string data;               // content of the file
  static inline std::vector<std::string> writes;  // one text per write command, without its last \n
  static inline std::string name;

  static inline bool works = true;         // the bridge answers
  static inline bool configZone = true;    // false: DAPLink of 2024
  static inline bool nameRefused = false;
  static inline bool clearWorks = true;
  static inline int clears = 0;
  static inline int overlaps = 0;  // exchanges started while the serial port was still sending
  static inline int writesLeft = -1;       // writes accepted before the refusals; -1: no limit
  static inline uint32_t writeMs = 0;
  static inline std::function<void()> onWrite;  // called at each attempt
  static inline std::function<void()> onClear;

  static inline std::vector<int> reads;    // sectors read
  static inline uint32_t sectorMs = 0;
  static inline uint64_t muteUntil = 0;    // silent until this time
  static inline int muteAt = 0;            // silent from this read (1 = the first one)...
  static inline uint32_t muteMs = 0;       // ...for this time
  static inline std::set<int> errors;      // reads that fail once
  static inline std::function<void(int)> onRead;

  static bool answers() { return works && Clock::ms >= muteUntil; }
};

class SteamiDaplinkBridge {
 public:
  bool hasConfigZone() { return Disk::configZone; }
};
