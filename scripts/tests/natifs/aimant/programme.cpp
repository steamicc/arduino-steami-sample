// SPDX-License-Identifier: GPL-3.0-or-later
// Runs a whole sketch of examples/exao/ (SKETCH, a path between quotes) in a simulated world, or its
// calculation alone. Used by ../../exao_aimant.py.
//
//   programme          the world on the standard input, one setting per line; then the pages, the
//                      console and the file on the standard output
//   programme calcul   one call per line on the standard input, one result per line

#include SKETCH

#include <SteamiBoard.h>
#include <SteamiDaplinkBridge.h>

#include <iostream>
#include <iterator>
#include <sstream>

void World::end() {
  std::cout << SteamiScreen::pages << "reads\t" << SteamiVL53L1X::blockedReads << "\nname\t"
            << Disk::name << "\nconsole\n" << Serial.out << "file\n" << Disk::data << std::flush;
  std::_Exit(0);
}

template <typename T>
static std::vector<T> list(std::istream& in) {
  return std::vector<T>(std::istream_iterator<T>(in), std::istream_iterator<T>());
}

static World::Periods periods(std::istream& in) {
  World::Periods found;
  long start, stop;
  while (in >> start >> stop) found.push_back({start, stop});
  return found;
}

static void readWorld() {
  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream in(line);
    std::string key;
    in >> key;
    if (key == "limit") in >> World::limit;
    if (key == "width") in >> World::width;
    if (key == "search") in >> World::searchMs;
    if (key == "show") in >> World::showBefore >> World::showAfter;
    if (key == "write") in >> World::writeMs;
    if (key == "chip") in >> World::chip;
    if (key == "never_ready") in >> World::neverReady;
    if (key == "magnet") World::magnet = list<long>(in);
    if (key == "presses") World::presses[0] = list<long>(in);
    if (key == "presses_b") World::presses[1] = list<long>(in);
    if (key == "held_a") World::held[0] = periods(in);
    if (key == "held_b") World::held[1] = periods(in);
    if (key == "period") in >> World::periodMs;
    if (key == "distances") World::distances = list<int>(in);
    if (key == "unplugged") World::unplugged = periods(in);
    if (key == "no_disk") Disk::nameRefused = true;
    if (key == "refused") Disk::writesLeft = 0;
    if (key == "file") {  // the rest of the input
      Disk::data.assign(std::istreambuf_iterator<char>(std::cin), {});
    }
  }
  for (int button = 0; button < 2; button++)
    for (const auto& period : World::held[button])
      World::presses[button].push_back(period.first);
}

static void calculate(std::istream& in) {
#if defined(PENDULE)
  std::vector<uint32_t> v = list<uint32_t>(in);
  if (v.size() == 3) {
    std::cout << periode(v[0], v[1], v[2]);
  } else {
    std::cout << reguliers(v.data(), v.size());
  }
#elif defined(TOURS)
  uint32_t passages, first, last, known, previous;
  in >> passages >> first >> last >> known >> previous;
  std::cout << toursParMinute(passages, first, last, known, previous);
#elif defined(LEVAGE)
  std::string what;
  in >> what;
  if (what == "puissance") {
    float kg;
    int mm, ms;
    in >> kg >> mm >> ms;
    std::cout << puissanceMw(kg, mm, ms);
  } else {  // montee n, then the times and the heights (there may be more than n of each)
    int n, start, end;
    in >> n;
    std::vector<int> all = list<int>(in);
    const size_t half = all.size() / 2;
    if (what == "orienter") orienter(all.data() + half, n);
    if (bornes(all.data(), all.data() + half, n, start, end)) {
      std::cout << start << " " << end << " " << all[half + start] << " " << all[half + end];
    } else {
      std::cout << "none";
    }
  }
#endif
  std::cout << "\n";
}

int main(int argc, char**) {
  if (argc > 1) {
    std::cout.precision(9);
    std::string line;
    while (std::getline(std::cin, line)) {
      std::istringstream in(line);
      calculate(in);
    }
    return 0;
  }
  readWorld();
  Clock::ms = World::ZERO - World::searchMs;  // the search of the bus ends at about 0
  setup();
  Disk::writeMs = World::writeMs;  // the header, at start-up, costs nothing here
  while (true) loop();
}
