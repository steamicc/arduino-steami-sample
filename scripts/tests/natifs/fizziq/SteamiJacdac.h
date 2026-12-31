// SPDX-License-Identifier: GPL-3.0-or-later
// A Jacdac bus with any modules: an object reads the device held for its class and its number.
#pragma once

#include <map>
#include <vector>

#include "Arduino.h"

constexpr uint8_t JACDAC_ID_SIZE = 8;

struct JacdacDevice {
  uint8_t id[JACDAC_ID_SIZE];
  std::vector<uint32_t> services;
  std::map<std::string, float> values;
  int blinks = 0;
  int index(uint32_t service) const {
    for (size_t i = 0; i < services.size(); i++)
      if (services[i] == service) return i + 1;
    return -1;
  }
};

struct JacdacBus {
  struct Guard {
    explicit Guard(JacdacBus&) {}
  };
  std::map<int, JacdacDevice> plugged;  // by the first byte of the id: sorted, as the real bus
  std::map<std::pair<std::string, int>, int> holders;
  bool silent = false;
  void start() {}
  void poll() {}
  void setLogger(void (*log)(const char*)) { silent = log == nullptr; }
  size_t deviceCount() const { return plugged.size(); }
  const JacdacDevice& device(size_t i) const { return std::next(plugged.begin(), i)->second; }
  const JacdacDevice* find(const uint8_t* id) const {
    const auto found = plugged.find(id[0]);
    return found == plugged.end() ? nullptr : &found->second;
  }
  bool hold(const uint8_t* id, const char* kind, int number) {
    holders[{kind, number}] = id[0];
    return true;
  }
  void plug(int n, std::vector<uint32_t> services, std::map<std::string, float> values) {
    JacdacDevice device;
    memset(device.id, n, sizeof(device.id));
    device.services = services;
    device.values = values;
    plugged[n] = device;
  }
};
inline JacdacBus Jacdac;

struct JacdacModule {
  std::string kind;
  int number;
  JacdacModule(const char* name, int n) : kind(name), number(n) {}
  virtual ~JacdacModule() = default;
  JacdacDevice& held() { return Jacdac.plugged.at(Jacdac.holders.at({kind, number})); }
  float value(const char* name) { return held().values.at(name); }
  void identify() { held().blinks++; }
};
#define MODULE(name, method)                              \
  struct name : JacdacModule {                            \
    explicit name(int number) : JacdacModule(#name, number) {} \
    float method() { return value(#method); }             \
  }
MODULE(JacdacSonarSensor, distance);
MODULE(JacdacSolarSensor, lightLevel);
MODULE(JacdacMoistureSensor, moisture);
MODULE(JacdacAccelerometer, strength);
MODULE(JacdacMagnetSensor, strength);
MODULE(JacdacRotaryButton, position);
MODULE(JacdacSlider, position);
MODULE(JacdacPhSensor, ph);
struct JacdacEnvSensor : JacdacModule {
  explicit JacdacEnvSensor(int number) : JacdacModule("JacdacEnvSensor", number) {}
  float temperature() { return value("temperature"); }
  float humidity() { return value("humidity"); }
};
