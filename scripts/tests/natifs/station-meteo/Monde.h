// SPDX-License-Identifier: GPL-3.0-or-later
// The world around the board in the tests of exao/station-meteo: the weather, the modules and
// what happens at given times. Used with the clock and the disk of ../faux.
#pragma once

#include <Arduino.h>

#include <map>
#include <string>
#include <utility>
#include <vector>

struct World {
  static inline uint64_t start = 0;
  static inline uint64_t limit = 60000;  // ms since the power-up
  static inline int32_t width = 240;     // of the screen, in pixels
  static inline uint32_t showMs = 0;     // duration of show()
  static inline uint32_t readMs = 0;     // of a reading of the Env Sensor
  static inline std::vector<std::pair<uint64_t, std::string>> events;  // time, command
  static inline std::string trace;  // the pages: time, then texts

  static inline std::map<std::string, bool> present = {
      {"env", true}, {"magnet", true}, {"light", true}, {"pressure", true}};
  static inline std::map<std::string, float> values = {
      {"temperature", 12.34f}, {"humidity", 65.4f}, {"pressure", 1013.25f}, {"light", 23.4f}};
  static inline bool asleep = false;  // an Env Sensor that is not awake answers zeros
  static inline double speed = 0;     // turns per minute of the anemometer
  static inline int lightReads = 0;
  static inline int readsOfA = 0;      // in this turn of loop()
  static inline int mostReadsOfA = 0;  // in one turn of loop()

  static uint64_t now() { return Clock::ms - start; }
  static float reading(const std::string& module, const std::string& name) {
    if (!present.at(module)) return NAN;
    return module == "env" && asleep ? 0 : values.at(name);
  }
};
