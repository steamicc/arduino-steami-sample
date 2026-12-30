// SPDX-License-Identifier: GPL-3.0-or-later
// Runs a whole sketch (SKETCH, a path between quotes) in the world given on the standard input, one
// setting per line. Used by ../../exao_deux_modules.py.
//
//   programme          what happened (pages, angles...), the console and the file
//   programme calcul   with PANNEAU only: one call per line on the standard input, one result per
//                      line

#include SKETCH

#include <SteamiDaplinkBridge.h>

#include <iostream>
#include <iterator>
#include <sstream>

static Periods refused;
static int goodReads = -1;  // sector reads before the errors

void World::end() {
  std::cout << trace << "asleep\t" << asleep << "\t\nsectors\t" << Disk::reads.size() << "\t\nname\t0\t"
            << Disk::name << "\nconsole\n" << Serial.out << "file\n" << Disk::data << std::flush;
  std::_Exit(0);
}

template <typename T>
static std::vector<std::pair<long, T>> pairs(std::istream& in) {
  std::vector<std::pair<long, T>> found;
  long time;
  std::string value;  // `in >> float` does not read nan
  while (in >> time >> value) found.push_back({time, static_cast<T>(std::stod(value))});
  return found;
}

static std::vector<long> times(std::istream& in) {
  return std::vector<long>(std::istream_iterator<long>(in), std::istream_iterator<long>());
}

static void readWorld() {
  static const std::map<std::string, SteamiButton> BUTTONS = {{"A", SteamiButton::A},
                                                              {"B", SteamiButton::B},
                                                              {"LEFT", SteamiButton::LEFT},
                                                              {"RIGHT", SteamiButton::RIGHT}};
  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream in(line);
    std::string key, name;
    in >> key;
    if (key == "limit") {
      in >> World::limit;
    } else if (key == "before_wrap") {
      in >> World::beforeWrap;
    } else if (key == "write") {
      in >> Disk::writeMs;
    } else if (key == "read") {
      in >> World::readMs;
    } else if (key == "show") {
      in >> World::showMs;
    } else if (key == "width") {
      in >> World::width;
    } else if (key == "press") {
      in >> name;
      SteamiButtons::presses[static_cast<int>(BUTTONS.at(name))] = times(in);
    } else if (key == "held_b") {
      SteamiButtons::heldB = pairs<long>(in);
    } else if (key == "plugged") {
      in >> name;
      Modules::sensors[name].plugged = pairs<long>(in);
    } else if (key == "values") {
      in >> name;
      Modules::sensors[name].values = pairs<float>(in);
    } else if (key == "replaced") {
      in >> name;
      in >> Modules::sensors[name].replacedAt >> Modules::sensors[name].replacement;
    } else if (key == "absent") {
      in >> name;
      Modules::absent[name] = pairs<long>(in);
    } else if (key == "silent") {
      Modules::silent = pairs<long>(in);
    } else if (key == "lamp") {
      Modules::lamp = pairs<float>(in);
    } else if (key == "held") {
      in >> name;
      Modules::heldMute = name == "mute";
      if (!Modules::heldMute) Modules::held = std::stof(name);
    } else if (key == "unnoticed") {
      Modules::unnoticed = true;
    } else if (key == "status") {
      in >> name;
      Modules::status.push_back({name, pairs<long>(in)});
    } else if (key == "overloads") {
      Modules::overloads = times(in);
    } else if (key == "no_disk") {
      Disk::works = false;
    } else if (key == "refused") {
      refused = pairs<long>(in);
    } else if (key == "good_reads") {
      in >> goodReads;
    } else if (key == "file") {  // the rest of the input
      Disk::data.assign(std::istreambuf_iterator<char>(std::cin), {});
    } else {
      std::cerr << "unknown setting: " << line << "\n";
      std::exit(2);
    }
  }
}

#ifdef PANNEAU
static void calculate(std::istream& in) {
  std::string what;
  in >> what;
  if (what == "pas") {
    int angle;
    float left, right;
    in >> angle >> left >> right;
    std::cout << versLaLumiere(angle, left, right);
  } else if (what == "approcher") {
    int angle, goal;
    in >> angle >> goal;
    std::cout << approcher(angle, goal);
  } else if (what == "echeance") {
    uint64_t time;
    in >> time;
    std::cout << prochaineEcheance(time);
  } else if (what == "attribuer") {  // "-" for a side without a module
    String sides[2], present[2];
    in >> sides[0] >> sides[1] >> present[0] >> present[1];
    for (String& side : sides)
      if (side == "-") side = "";
    attribuer(sides, present);
    std::cout << sides[0] << " " << sides[1];
  }
}
#endif

int main(int argc, char**) {
#ifdef PANNEAU
  if (argc > 1) {
    std::string line;
    while (std::getline(std::cin, line)) {
      std::istringstream in(line);
      calculate(in);
      std::cout << "\n";
    }
    return 0;
  }
#else
  (void)argc;
#endif
  readWorld();
  Disk::onRead = [](int number) {
    if (goodReads >= 0 && number > goodReads) Disk::errors.insert(number);
  };
  Disk::onWrite = [] {
    Disk::writesLeft = World::in(refused) ? 0 : -1;
    if (Disk::writesLeft != 0) {
      World::log("write", std::to_string(static_cast<int>(lroundf(Modules::arm))));
    }
  };
  Clock::ms = World::zero();
  setup();
  while (true) loop();
}
