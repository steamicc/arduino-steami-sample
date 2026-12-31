// SPDX-License-Identifier: GPL-3.0-or-later
// A Bluetooth link: writeValue() cuts what does not fit and tells what left, as the library.
#pragma once

#include <vector>

#include "Arduino.h"

enum { BLENotify = 1, BLEWrite = 2, BLEWriteWithoutResponse = 4 };

struct Link {
  static inline bool radio = true, connected = false;
  static inline int mtu = 23;
  static inline std::vector<std::string> sent;
};

struct BLECharacteristic {
  int size;
  BLECharacteristic(const char*, int, int valueSize) : size(valueSize) {}
  bool subscribed() { return Link::connected; }
  int writeValue(const uint8_t* data, int length) {
    length = min(min(length, size), Link::mtu - 3);
    Link::sent.emplace_back(reinterpret_cast<const char*>(data), length);
    return length;
  }
};
struct BLEService {
  explicit BLEService(const char*) {}
  void addCharacteristic(BLECharacteristic&) {}
};
struct FakeBLE {
  std::string name;
  bool begin() { return Link::radio; }
  void setLocalName(const char* text) { name = text; }
  void setAdvertisedService(BLEService&) {}
  void addService(BLEService&) {}
  void setAdvertisingInterval(int) {}
  void advertise() {}
  void poll() {}
  bool connected() { return Link::connected; }
};
inline FakeBLE BLE;
