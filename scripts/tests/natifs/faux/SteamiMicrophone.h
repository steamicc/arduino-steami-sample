// SPDX-License-Identifier: GPL-3.0-or-later
// Fake microphone. Windows as those of the driver: setWindow() drops the one in progress.
#pragma once

#include <Arduino.h>

#include <functional>

class SteamiMicrophone {
 public:
  static inline std::function<float(uint64_t)> sound;  // level at a time of Clock::ms, in dB
  static inline std::function<bool()> mute;            // silent now?

  void setWindow(uint16_t ms) {
    _window = ms;
    if (_running) {
      takeLast();
      _from = Clock::ms;
    }
  }
  bool begin() {
    if (mute()) {
      _running = false;
      return false;
    }
    if (!_running) _from = Clock::ms;
    _running = true;
    return true;
  }
  bool levelReady() {
    takeLast();
    return _end != 0 && _end != _done;
  }
  float read() {
    takeLast();
    _done = _end;
    return _running ? _level : NAN;
  }

 private:
  // Takes the last window that ended; keeps the previous one when none did.
  void takeLast() {
    if (!_running || mute()) return;
    const uint64_t count = (Clock::ms - _from) / _window;
    if (count == 0) return;
    _end = _from + count * _window;
    // A window that begins in one sound and ends in another takes the loudest.
    _level = max(sound(_end - 1), sound(_end - _window));
    _from = _end;
  }

  uint32_t _window = 100;
  bool _running = false;
  uint64_t _from = 0;  // start of the window in progress
  uint64_t _end = 0;   // end of the last window
  uint64_t _done = 0;  // end of the last window read
  float _level = NAN;
};
