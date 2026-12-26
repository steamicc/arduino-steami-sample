// SPDX-License-Identifier: GPL-3.0-or-later
// Runs the whole sketch (SKETCH, a path between quotes) in the world given on the standard input,
// one setting per line. Used by ../../test_exao_station_meteo.py.
//
//   programme          the pages, then the console, then the file
//   programme calcul   passages and ms on each line of the standard input: the speed

#include SKETCH

#include <SteamiDaplinkBridge.h>

#include <iostream>
#include <iterator>
#include <sstream>

static void end() {
  std::cout << World::trace << "lightReads\t" << World::lightReads << "\nreadsOfA\t"
            << World::mostReadsOfA << "\nname\t" << Disk::name << "\nconsole\n"
            << Serial.out << "file\n"
            << Disk::data << std::flush;
  std::_Exit(0);
}

static void apply(const std::string& command) {
  static const std::map<std::string, SteamiButton> BUTTONS = {{"A", SteamiButton::A},
                                                              {"B", SteamiButton::B},
                                                              {"LEFT", SteamiButton::LEFT},
                                                              {"RIGHT", SteamiButton::RIGHT}};
  std::istringstream in(command);
  std::string key, name, value;
  in >> key >> name;
  if (key == "press") {
    SteamiButtons::pending[static_cast<int>(BUTTONS.at(name))] = true;
  } else if (key == "plug") {
    World::present.at(name) = true;
  } else if (key == "unplug") {
    World::present.at(name) = false;
  } else if (key == "value") {
    in >> value;
    World::values.at(name) = std::stof(value);
  } else if (key == "speed") {
    World::speed = std::stod(name);
  } else if (key == "asleep") {
    World::asleep = name == "1";
  } else if (key == "writes_left") {
    Disk::writesLeft = std::stoi(name);
  } else if (key == "disk") {
    Disk::works = name == "1";
  } else if (key == "held_b") {
    SteamiButtons::heldB = name == "1";
  } else if (key == "write_ms") {
    Disk::writeMs = std::stoul(name);
  } else if (key == "sector_ms") {
    Disk::sectorMs = std::stoul(name);
  } else if (key == "width") {
    World::width = std::stoi(name);
  } else if (key == "show_ms") {
    World::showMs = std::stoul(name);
  } else if (key == "read_ms") {
    World::readMs = std::stoul(name);
  } else if (key == "step_ms") {
    Clock::stepMs = std::stoul(name);
  } else if (key == "limit") {
    World::limit = std::stoull(name);
  } else {
    std::cerr << "unknown setting: " << command << "\n";
    std::exit(2);
  }
}

static void readWorld() {
  std::string line;
  while (std::getline(std::cin, line)) {
    if (line == "file") {  // the rest of the input
      Disk::data.assign(std::istreambuf_iterator<char>(std::cin), {});
    } else if (line.compare(0, 3, "at ") == 0) {  // in the order of the times
      std::istringstream in(line.substr(3));
      uint64_t time;
      in >> time;
      World::events.push_back({time, line.substr(3 + static_cast<size_t>(in.tellg()))});
    } else {
      apply(line);
    }
  }
}

int main(int argc, char**) {
  if (argc > 1) {
    Compteur compteur;
    while (std::cin >> compteur.passages >> compteur.dureeMs)
      std::cout << toursParMinute(compteur) << "\n";
    return 0;
  }
  Clock::ms = World::start = (1ULL << 32) - 45000;  // millis() wraps early in every test
  anemometre = JacdacMagnetSensor();                // built before the start of the clock
  readWorld();
  Clock::onDelay = [] {
    while (!World::events.empty() && World::now() >= World::events.front().first) {
      apply(World::events.front().second);
      World::events.erase(World::events.begin());
    }
    if (World::now() >= World::limit) end();
  };
  setup();
  while (true) {
    World::readsOfA = 0;
    loop();
    World::mostReadsOfA = max(World::mostReadsOfA, World::readsOfA);
  }
}
