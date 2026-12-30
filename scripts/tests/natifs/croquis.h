// SPDX-License-Identifier: GPL-3.0-or-later
// Runs a whole sketch on the fakes. Include it, then the .ino, whose screen and buttons are named
// ecran and boutons, then call run().
#pragma once

#include "essai.h"

extern SteamiScreen ecran;
extern SteamiButtons boutons;
void setup();
void loop();

const uint32_t HOUR = 3600;
const std::string BLACK = "";  // a page with nothing on it

// What happens around the board; the times are in seconds since the start-up.
struct World {
  struct Event {
    double at;
    std::function<void()> action;
  };
  struct Shown {
    double at;
    std::string texts;  // title|value|unit|line|line
  };
  struct Stop {};

  static inline uint64_t start = 0;
  static inline double limit = 0;
  static inline std::vector<Event> events;
  static inline std::vector<Shown> pages;
  static inline int turn = 0;  // of loop(); 0 during setup()

  static double now() { return (Clock::ms - start) / 1000.0; }

  static void tick() {
    for (size_t i = 0; i < events.size();) {
      if (events[i].at > now()) {
        i++;
        continue;
      }
      const std::function<void()> action = events[i].action;
      events.erase(events.begin() + i);
      action();
    }
    if (now() > limit) throw Stop();
  }

  // The page on the screen at a time.
  static std::string page(double at) {
    std::string texts = "none";
    for (const Shown& shown : pages)
      if (shown.at <= at) texts = shown.texts;
    return texts;
  }

  // The pages with a text shown between two times, one per line.
  static std::string lit(double from, double to = 1e9) {
    std::string all;
    for (const Shown& shown : pages)
      if (shown.at >= from && shown.at < to && shown.texts != BLACK) all += shown.texts + "\n";
    return all;
  }
};

inline World::Event A(double at) {
  return {at, [] { boutons.press(SteamiButton::A); }};
}
inline World::Event B(double at) {
  return {at, [] { boutons.press(SteamiButton::B); }};
}

// The texts of releve.cpp, of suivi.cpp and of these sketches that 128 px replaces by shorter ones.
inline bool wideOnly(const std::string& text) {
  return text == "A : sans fichier" || text == "Enregistrement" || text == "Écriture refusée" ||
         text == "Non enregistré" || text == "Capteur absent" || text.rfind("Reprise : ", 0) == 0;
}

// Runs the sketch until a time. stepMs: each delay() lasts at least this, to go faster.
inline void run(double seconds, std::vector<World::Event> events, uint32_t stepMs = 0) {
  World::start = Clock::ms;
  World::limit = seconds;
  World::events = events;
  Clock::stepMs = stepMs;
  Clock::onDelay = World::tick;
  boutons.onCall = World::tick;
  ecran.onShow = [] {
    // The same rule as ../ecran.py. On 128 px, a title or a last line is cut after 13 characters,
    // the lines between them after 14. Every page is checked for 128 px, except the texts that the
    // sketch keeps for 240 px, where they are whole.
    std::string texts;
    const Texts& page = ecran.shown.back();
    for (size_t i = 0; i < page.size(); i++) {
      size_t length = 0;
      for (const char c : page[i]) length += (c & 0xC0) != 0x80;
      const size_t most = i == 0 || i == page.size() - 1 ? 13 : 14;
      if (i != 1 && length > most && !(ecran.width() > 200 && wideOnly(page[i])))
        fail(__LINE__, "cut on 128 px: " + page[i]);
      texts += (i > 0 ? "|" : "") + page[i];
      if (i == 1) texts += "|" + ecran.unit;
    }
    World::pages.push_back({World::now(), texts});
  };
  if (Disk::sectorMs == 0) Disk::sectorMs = 200;
  if (Disk::writeMs == 0) Disk::writeMs = 300;
  try {
    setup();
    while (true) {
      World::turn++;
      loop();
    }
  } catch (const World::Stop&) {
  }
}

// The lines of the file after the header, without the empty ones.
inline std::vector<std::string> rows() {
  std::vector<std::string> all;
  std::istringstream data(Disk::data);
  std::string row;
  std::getline(data, row);
  while (std::getline(data, row))
    if (!row.empty()) all.push_back(row);
  return all;
}

// Column n (0: temps_s) of each line, joined by '|'.
inline std::string column(int n) {
  std::vector<std::string> cells;
  for (const std::string& row : rows()) {
    size_t from = 0;
    for (int i = 0; i < n; i++) from = row.find(';', from) + 1;
    cells.push_back(row.substr(from, row.find(';', from) - from));
  }
  return join(cells);
}

inline bool startsWith(const std::string& text, const std::string& start) {
  return text.compare(0, start.size(), start) == 0;
}
inline bool contains(const std::string& text, const std::string& part) {
  return text.find(part) != std::string::npos;
}

// Counts the readings of A in each turn of loop(): with two, a press made between them on a black
// page would be taken for a pause.
struct ReadsOfA {
  static inline std::map<int, int> perTurn;
  static void count() {
    boutons.afterPressed = [](SteamiButton button) {
      if (button == SteamiButton::A && World::turn > 0) perTurn[World::turn]++;
    };
  }
  static int most() {
    int n = 0;
    for (const auto& turn : perTurn) n = max(n, turn.second);
    return n;
  }
};

// Presses A right after the first reading of `button` that follows a time.
inline void pressAfterReading(SteamiButton button, double at) {
  boutons.afterPressed = [button, at](SteamiButton read) {
    static bool done = false;
    if (done || read != button || World::now() < at) return;
    done = true;
    boutons.press(SteamiButton::A);
  };
}
