// SPDX-License-Identifier: GPL-3.0-or-later
// Fake SteamiDistance: only begin(). The sketches read the chip themselves.
#pragma once

#include "World.h"

// Copies of SteamiVL53L1X_const.h (STeaMi 0.81.0).
constexpr uint8_t VL53L1X_I2C_DEFAULT_ADDR = 0x29;
constexpr uint16_t REG_SYSTEM_START = 0x0087;
constexpr uint8_t RANGING_START = 0x40;
constexpr uint8_t RANGING_STOP = 0x00;
constexpr uint16_t REG_GPIO_HV_MUX_CTRL = 0x0030;
constexpr uint8_t GPIO_HV_MUX_CTRL_POLARITY = 0x10;
constexpr uint16_t REG_GPIO_TIO_HV_STATUS = 0x0031;
constexpr uint8_t GPIO_TIO_HV_STATUS_DATA_READY = 0x01;
constexpr uint16_t REG_SYSTEM_INTERRUPT_CLEAR = 0x0086;
constexpr uint8_t INTERRUPT_CLEAR = 0x01;
constexpr uint16_t REG_RESULT_RANGE_STATUS = 0x0089;
constexpr uint8_t RESULT_BLOCK_SIZE = 17;
constexpr uint8_t RESULT_DISTANCE_MSB_OFFSET = 13;
constexpr uint8_t RESULT_DISTANCE_LSB_OFFSET = 14;
constexpr uint8_t RANGE_STATUS_MASK = 0x1F;
constexpr uint8_t RANGE_STATUS_RAW_VALID = 9;

class SteamiDistance {
 public:
  bool begin() { return World::sensor; }
};
