// SPDX-License-Identifier: GPL-3.0-or-later
// Fake board: the DAPLink bridge, and the drivers of the temperature sensors.
#pragma once

#include "SteamiDaplinkBridge.h"

enum class SteamiChip { BME280, WSEN_HIDS, WSEN_PADS };
inline const char* steamiChipName(SteamiChip chip) {
  static const char* const names[] = {"BME280", "WSEN-HIDS", "WSEN-PADS"};
  return names[static_cast<int>(chip)];
}

// What the temperature and humidity sensors read, and the correction of their driver.
struct Air {
  static inline bool present = true;
  static inline SteamiChip chip = SteamiChip::BME280;
  static inline float temperature = 24.7f;
  static inline float humidity = 38;
  static inline float stored = 0;   // offset of the config zone
  static inline float applied = 0;  // offset of the shared driver
};

// The shared driver: its correction changes the temperature, not the humidity.
struct FakeSensorDriver {
  void setTemperatureOffset(float offset) { Air::applied = offset; }
};

struct FakeBoard {
  SteamiDaplinkBridge bridge;
  FakeSensorDriver sensor;

  SteamiDaplinkBridge* daplinkBridge() { return Disk::answers() ? &bridge : nullptr; }
  bool isV1c() { return Air::chip == SteamiChip::BME280; }
  FakeSensorDriver* bme280() { return driver(SteamiChip::BME280); }
  FakeSensorDriver* wsenHids() { return driver(SteamiChip::WSEN_HIDS); }
  FakeSensorDriver* wsenPads() { return driver(SteamiChip::WSEN_PADS); }

 private:
  FakeSensorDriver* driver(SteamiChip chip) {
    return Air::present && chip == Air::chip ? &sensor : nullptr;
  }
};
inline FakeBoard Steami;
