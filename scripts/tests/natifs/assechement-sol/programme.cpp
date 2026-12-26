// SPDX-License-Identifier: GPL-3.0-or-later
// examples/exao/assechement-sol (SKETCH, a path between quotes) on the real modules and the fakes of
// ../faux: reads a scenario on the standard input, and prints the pages, the console and the file
// (see ../../test_exao_assechement_sol.py).

#include "../croquis.h"

// Fake Moisture Sensor, unplugged or slow to wake up.
class JacdacMoistureSensor {
 public:
  static inline float soil = 45.32f;  // percent
  static inline bool plugged = true;
  static inline int falseZeros = 0;  // readings that give 0 before the first measure

  static inline int reads = 0;

  float moisture() {
    reads++;
    if (!plugged) return NAN;
    if (falseZeros > 0) {
      falseZeros--;
      return 0;
    }
    return soil;
  }
};

#include SKETCH

static void set(const std::string& name, const std::string& value) {
  const double number = atof(value.c_str());
  if (name == "press") {
    boutons.press(value == "A" ? SteamiButton::A : SteamiButton::B);
  } else if (name == "hold_b") {
    boutons.held[static_cast<int>(SteamiButton::B)] = number != 0;
  } else if (name == "soil") {
    JacdacMoistureSensor::soil = number;
  } else if (name == "probe") {
    JacdacMoistureSensor::plugged = number != 0;
  } else if (name == "false_zeros") {
    JacdacMoistureSensor::falseZeros = number;
  } else if (name == "board") {
    Air::present = number != 0;
  } else if (name == "chip") {
    Air::chip = static_cast<SteamiChip>(static_cast<int>(number));
  } else if (name == "offset") {
    Air::stored = number;
  } else if (name == "temperature") {
    Air::temperature = number;
  } else if (name == "humidity") {
    Air::humidity = number;
  } else if (name == "disk") {
    Disk::works = number != 0;
  } else if (name == "writes_left") {
    Disk::writesLeft = number;
  } else if (name == "disk_ms") {
    Disk::sectorMs = Disk::writeMs = number;
  } else if (name == "width") {
    SteamiScreen::panel = number;
  } else if (name == "line") {
    Disk::data += value + "\n";
  } else {
    fail(__LINE__, "unknown: " + name);
  }
}

// First line: duration in s, shortest delay() in ms. Then "time<tab>name<tab>value"; a negative time
// is before the start-up.
TEST(scenario) {
  double seconds;
  uint32_t stepMs;
  std::cin >> seconds >> stepMs;
  std::vector<World::Event> events;
  std::string at, name, value;
  std::cin.ignore();
  while (std::getline(std::cin, at, '\t') && std::getline(std::cin, name, '\t') &&
         std::getline(std::cin, value)) {
    if (atof(at.c_str()) < 0) {
      set(name, value);
    } else {
      events.push_back({atof(at.c_str()), [name, value] { set(name, value); }});
    }
  }
  run(seconds, events, stepMs);
  std::cout << "name\t" << Disk::name << "\n";
  std::cout << "reads\t" << JacdacMoistureSensor::reads << "\n";
  for (const World::Shown& page : World::pages)
    std::cout << "page\t" << page.at << "\t" << page.texts << "\n";
  std::istringstream console(Serial.out);
  while (std::getline(console, value)) std::cout << "console\t" << value << "\n";
  std::istringstream data(Disk::data);
  while (std::getline(data, value)) std::cout << "file\t" << value << "\n";
}

// Prints the humidity of the air for each "humidity read, temperature read, temperature of the air".
TEST(humidity) {
  float read, readC, airC;
  while (std::cin >> read >> readC >> airC) std::cout << humiditeCorrigee(read, readC, airC) << "\n";
  std::cout << humiditeCorrigee(38, NAN, NAN) << "\n";
}
