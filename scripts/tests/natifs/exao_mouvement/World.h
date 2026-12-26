// SPDX-License-Identifier: GPL-3.0-or-later
// The simulated world of the ExAO motion sketches, filled by main.cpp from a scenario. Same rules
// as the World of the MicroPython tests, so that both programs can be compared.
#pragma once

#include <Arduino.h>
#include <SteamiDaplinkBridge.h>

#include <string>
#include <vector>

struct World {
  static constexpr uint32_t PERIOD_MS = 38;  // of the distance sensor in fast mode

  struct Span {
    uint64_t from, to;
  };
  struct Force {
    uint64_t until;
    float x, y, z;
  };

  static inline uint64_t start = 0;         // value of the clock at power-up
  static inline std::vector<uint64_t> presses;  // of A
  static inline uint32_t screenMs = 0;      // time of a page
  static inline int width = 240;            // of the screen, in px; 128 on V1a and V1b
  static inline int shift = 0;              // yOffset of the last value shown

  // VL53L1X
  static inline bool sensor = true;         // begin() finds it
  static inline std::vector<int> distances;    // mm at each multiple of PERIOD_MS; -1: nothing
  static inline std::vector<int> statuses;     // raw status of each measure, in turn; 9: valid
  static inline bool polarity = false;         // the chip tells a measure by 0 instead of 1
  static inline std::vector<Span> silences;    // no answer on the bus
  static inline uint32_t silenceMs = 1;     // time that a transaction takes to fail then
  static inline std::vector<Span> stops;       // answers, but measures no more
  static inline uint64_t taken = 0;         // time of the last measure read
  static inline std::vector<std::string> registers;  // writes, in hexadecimal
  static inline int measures = 0;

  // ISM330DL
  static inline std::vector<Force> forces;
  static inline std::vector<int> missing;   // reads that fail, from 0
  static inline int slowRead = -1;
  static inline uint32_t slowMs = 0;
  static inline std::vector<uint64_t> accelReads;

  static uint64_t now() { return Clock::ms - start; }
  static bool in(const std::vector<Span>& spans) {
    for (const Span& span : spans)
      if (span.from <= now() && now() < span.to) return true;
    return false;
  }
};
