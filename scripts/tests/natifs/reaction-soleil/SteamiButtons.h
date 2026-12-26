// SPDX-License-Identifier: GPL-3.0-or-later
// Fake buttons, pressed at the times of World's scenario. As with the real ones, the first call
// only takes the levels (a press made before it is lost, even if the button is still held) and
// several presses give one. A button held for a long time is one press.
#pragma once

#include <Arduino.h>

#include <vector>

enum class SteamiButton { NONE, A, B, MENU, UP, DOWN, LEFT, RIGHT };

struct Stop {};  // thrown at the end of the scenario

class SteamiButtons {
 public:
  struct Press {
    long long at;
    SteamiButton button;
    long long until = at;  // released at this time; by default a tap, too short for isPressed()
    bool taken = false;    // already given by wasPressed()
  };
  static inline std::vector<Press> presses;
  static inline long long limit = 200000;
  static inline uint32_t readMs = 0;  // a read costs a little

  bool begin() { return true; }
  bool isPressed(SteamiButton button) {
    prime();
    if (World::now() > limit) throw Stop();
    for (const Press& press : presses)
      if (press.button == button && press.at <= World::now() && World::now() < press.until)
        return true;
    return false;
  }
  bool wasPressed(SteamiButton button) {
    prime();
    Clock::ms += readMs;
    if (World::now() > limit) throw Stop();
    return take(button);
  }

 private:
  static bool take(SteamiButton button) {
    bool pressed = false;
    for (Press& press : presses) {
      if (!press.taken && press.at <= World::now() &&
          (button == SteamiButton::NONE || press.button == button)) {
        press.taken = true;
        pressed = true;
      }
    }
    return pressed;
  }
  void prime() {
    if (!_primed) take(SteamiButton::NONE);
    _primed = true;
  }
  bool _primed = false;
};
