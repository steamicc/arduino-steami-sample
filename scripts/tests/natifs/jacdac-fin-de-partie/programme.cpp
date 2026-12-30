// SPDX-License-Identifier: GPL-3.0-or-later
// Plays one game of the sketch SKETCH to its end, then: "unplug" takes the knob away after 5 s and
// gives it back 1 s later; "press" presses it after 5 s; "stay" does nothing. Prints one line per
// page shown and per act, and stops 8 s after the end of the game.
// Arguments: TEXT_OF_THE_END STEP PRESSES(0|1) unplug|press|stay

#include SKETCH

#include <iostream>

struct Stop {};

int main(int argc, char** argv) {
  if (argc != 5) return 2;
  const std::string end = argv[1], act = argv[4];
  Player::step = atoi(argv[2]);
  Player::presses = atoi(argv[3]) != 0;
  int64_t endedAt = -1;
  int done = 0;
  Player::onPage = [&](const std::string& page) {
    std::cout << page << "\n";
    Player::ended = page.find(end) != std::string::npos;
    if (Player::ended && endedAt < 0) endedAt = Clock::ms;
  };
  Clock::onDelay = [&] {
    if (Clock::ms > 120000) throw Stop();  // a game that does not end
    if (endedAt < 0) return;
    const int64_t since = Clock::ms - endedAt;
    if (done == 0 && since >= 5000) {
      done = 1;
      std::cout << "# " << act << "\n";
      if (act == "unplug") Player::plugged = false;
      if (act == "press") Player::pressNow = true;
    } else if (done == 1 && since >= 6000) {
      done = 2;
      if (act == "unplug") std::cout << "# plug\n";
      Player::plugged = true;
    } else if (since >= 8000) {
      throw Stop();
    }
  };
  try {
    setup();
    while (true) loop();
  } catch (const Stop&) {
  }
  return 0;
}
