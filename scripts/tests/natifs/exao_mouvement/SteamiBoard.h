// SPDX-License-Identifier: GPL-3.0-or-later
// Fake board: the DAPLink bridge, and the internal I2C bus with the VL53L1X at its registers.
#pragma once

#include "SteamiDistance.h"
#include "World.h"

class TwoWire {
 public:
  void beginTransmission(uint8_t address) {
    _addressed = address == VL53L1X_I2C_DEFAULT_ADDR;
    _out.clear();
  }
  size_t write(uint8_t byte) {
    _out.push_back(byte);
    return 1;
  }
  size_t write(const uint8_t* bytes, size_t length) {
    _out.insert(_out.end(), bytes, bytes + length);
    return length;
  }
  uint8_t endTransmission(bool = true) {
    if (!answers()) return 2;
    _register = _out[0] << 8 | _out[1];
    if (_out.size() > 2) {
      if (_register == REG_SYSTEM_INTERRUPT_CLEAR) {
        World::taken = latest();
      } else {
        std::string text;
        char hex[8];
        for (uint8_t byte : _out) {
          snprintf(hex, sizeof(hex), "%02x", byte);
          text += hex;
        }
        World::registers.push_back(text);
      }
    }
    return 0;
  }
  uint8_t requestFrom(uint8_t, uint8_t length) {
    if (!answers()) return 0;
    _in.assign(length, 0);
    _next = 0;
    if (_register == REG_GPIO_TIO_HV_STATUS) {
      const bool ready = latest() > World::taken && !World::in(World::stops);
      _in[0] = ready != World::polarity ? 1 : 0;
    } else if (_register == REG_GPIO_HV_MUX_CTRL) {
      _in[0] = World::polarity ? GPIO_HV_MUX_CTRL_POLARITY : 0;
    } else if (_register == 0x00DE) {  // clock of the chip: only 10 bits count
      _in[0] = 0xFE;
      _in[1] = 0x34;
    } else if (_register == REG_RESULT_RANGE_STATUS) {
      const size_t index = latest() / World::PERIOD_MS;
      const int mm = index < World::distances.size() ? World::distances[index] : -1;
      World::measures++;
      // Without a target the chip still gives a distance, with another status.
      const std::vector<int>& statuses = World::statuses;
      int status = RANGE_STATUS_RAW_VALID;
      if (!statuses.empty()) status = statuses[index % statuses.size()];
      _in[0] = 0xE0 | (mm >= 0 ? status : 4);
      _in[RESULT_DISTANCE_MSB_OFFSET] = (mm >= 0 ? mm : 555) >> 8;
      _in[RESULT_DISTANCE_LSB_OFFSET] = (mm >= 0 ? mm : 555) & 0xFF;
    }
    return length;
  }
  int read() { return _next < _in.size() ? _in[_next++] : -1; }

 private:
  // Time of the last measure finished.
  static uint64_t latest() { return World::now() / World::PERIOD_MS * World::PERIOD_MS; }
  bool answers() {
    if (!_addressed) return false;
    if (!World::in(World::silences)) return true;
    delay(World::silenceMs);
    World::taken = World::now();
    return false;
  }

  bool _addressed = false;
  uint16_t _register = 0;
  std::vector<uint8_t> _out;
  std::vector<uint8_t> _in;
  size_t _next = 0;
};

struct FakeBoard {
  SteamiDaplinkBridge bridge;
  TwoWire bus;
  TwoWire& wire() { return bus; }
  SteamiDaplinkBridge* daplinkBridge() { return Disk::answers() ? &bridge : nullptr; }
};
inline FakeBoard Steami;
