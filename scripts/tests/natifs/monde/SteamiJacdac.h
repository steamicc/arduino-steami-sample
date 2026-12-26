// SPDX-License-Identifier: GPL-3.0-or-later
// Fake Jacdac bus: a sensor, always there, and a relay that comes and goes.
#pragma once

#include <Arduino.h>

constexpr uint8_t JACDAC_ID_SIZE = 8;

inline void jacdacHexId(const uint8_t id[JACDAC_ID_SIZE], char out[2 * JACDAC_ID_SIZE + 1]) {
  for (int i = 0; i < JACDAC_ID_SIZE; i++) sprintf(out + 2 * i, "%02x", id[i]);
}

struct JacdacDevice {
  uint8_t id[JACDAC_ID_SIZE];
  uint32_t service;
  int index(uint32_t serviceClass) const { return serviceClass == service ? 1 : -1; }
};

class JacdacBus {
 public:
  struct Guard {
    explicit Guard(JacdacBus&) {}
    ~Guard() {}
  };
  size_t deviceCount() { return World::call(&Hooks::relay_known) ? 2 : 1; }
  JacdacDevice device(size_t i) {
    if (i == 0) return {{0xAA}, 0x1D4AA3B3};
    return {{0xBE, 0x5E}, 0x183FE656};
  }
  bool get(const JacdacDevice& device, uint8_t index, uint16_t reg, uint8_t* out, uint8_t& len) {
    if (device.id[0] != 0xBE || index != 1 || reg != 0x01 || len < 1) abort();
    const int state = World::call(&Hooks::relay_state);
    if (state < 0) return false;
    out[0] = state;
    len = 1;
    return true;
  }
};
inline JacdacBus Jacdac;

class JacdacRelay {
 public:
  bool isConnected() { return World::call(&Hooks::relay_known); }
  String deviceId() { return isConnected() ? "be5e000000000000" : ""; }
  // As the real ones: tell nothing about the answer.
  void on() {
    if (isConnected()) World::call(&Hooks::relay_order, 1);
  }
  void off() {
    if (isConnected()) World::call(&Hooks::relay_order, 0);
  }
  bool isOn() { return isConnected() && World::call(&Hooks::relay_state) > 0; }
};

class JacdacMoistureSensor {
 public:
  float moisture() { return World::call(&Hooks::moisture); }
};

class JacdacSolarSensor {
 public:
  float lightLevel() { return World::call(&Hooks::light); }
};
