// SPDX-License-Identifier: GPL-3.0-or-later
// Fake buttons. As the real ones, the first call only takes the levels: a press made before it is
// lost.
#pragma once

#include <functional>

enum class SteamiButton { A, B };

class SteamiButtons {
 public:
  bool held[2] = {false, false};
  bool pending[2] = {false, false};
  std::function<void()> onCall;                    // called before each reading
  std::function<void(SteamiButton)> afterPressed;  // called after each wasPressed()

  void press(SteamiButton button) { pending[static_cast<int>(button)] = true; }

  bool begin() { return true; }
  bool isPressed(SteamiButton button) {
    if (onCall) onCall();
    prime();
    return held[static_cast<int>(button)];
  }
  bool wasPressed(SteamiButton button) {
    if (onCall) onCall();
    prime();
    bool& flag = pending[static_cast<int>(button)];
    const bool pressed = flag;
    flag = false;
    if (afterPressed) afterPressed(button);
    return pressed;
  }

 private:
  void prime() {
    if (!_primed) pending[0] = pending[1] = false;
    _primed = true;
  }
  bool _primed = false;
};
