// SPDX-License-Identifier: GPL-3.0-or-later
// Runs one sketch (macro SKETCH) in a scenario given as "key=value" arguments, prints its trace,
// then the USB file after a line "file":
//   press=TIME:BUTTON[:DURATION] (repeatable; without DURATION, a tap)   limit=TIME
//   file=PATH (the USB file at start-up)
//   width=PX (of the screen, 240 without it)
//   disk=0 (no disk)   refuse=FROM:TO (writes refused)   write=MS   button=MS (cost of a read)
//   plan=early:MS|react:MS|none:0 (temps-reaction, repeatable: the press of the next trial)
//   wait=MS (temps-reaction, repeatable: what the next random() returns; 2000 after the last one)
//   light=PERCENT   dark=FROM:TO (repeatable)   sensor=MS (ensoleillement)

#include SKETCH

#include <SteamiDaplinkBridge.h>
#include <SteamiJacdac.h>

#include <deque>
#include <fstream>
#include <map>
#include <sstream>

static std::deque<std::pair<std::string, long long>> plan;
static std::deque<long> waits;
static long long reaction = -1;
static std::vector<std::pair<long long, long long>> refused;

static void pressA(long long at) { SteamiButtons::presses.push_back({at, SteamiButton::A}); }

static long trial(long low, long high) {
  World::trace("random", std::to_string(low) + " " + std::to_string(high));
  long wait = 2000;
  if (!waits.empty()) {
    wait = waits.front();
    waits.pop_front();
  }
  reaction = -1;
  if (plan.empty()) return wait;
  if (plan.front().first == "early") pressA(World::now() + plan.front().second);
  if (plan.front().first == "react") reaction = plan.front().second;
  plan.pop_front();
  return wait;
}
static void signalled() {
  if (reaction >= 0) pressA(World::now() + reaction);
}

static SteamiButton buttonOf(const std::string& name) {
  static const std::map<std::string, SteamiButton> all = {
      {"A", SteamiButton::A},       {"B", SteamiButton::B},       {"UP", SteamiButton::UP},
      {"DOWN", SteamiButton::DOWN}, {"LEFT", SteamiButton::LEFT}, {"RIGHT", SteamiButton::RIGHT}};
  return all.at(name);
}

static void option(const std::string& argument) {
  const size_t equal = argument.find('=');
  const std::string key = argument.substr(0, equal);
  const std::string text = argument.substr(equal + 1);
  const size_t colon = text.find(':');
  const std::string first = text.substr(0, colon);
  const std::string second = colon == std::string::npos ? "" : text.substr(colon + 1);
  if (key == "press") {
    const long long at = std::stoll(first);
    const size_t next = second.find(':');
    const long long held = next == std::string::npos ? 0 : std::stoll(second.substr(next + 1));
    SteamiButtons::presses.push_back({at, buttonOf(second.substr(0, next)), at + held});
  } else if (key == "limit") {
    SteamiButtons::limit = std::stoll(text);
  } else if (key == "file") {
    std::stringstream content;
    content << std::ifstream(text).rdbuf();
    Disk::data = content.str();
  } else if (key == "width") {
    World::width = std::stoi(text);
  } else if (key == "disk") {
    Disk::works = text != "0";
  } else if (key == "refuse") {
    refused.push_back({std::stoll(first), std::stoll(second)});
  } else if (key == "write") {
    Disk::writeMs = std::stoul(text);
  } else if (key == "button") {
    SteamiButtons::readMs = std::stoul(text);
  } else if (key == "plan") {
    plan.push_back({first, std::stoll(second)});
  } else if (key == "wait") {
    waits.push_back(std::stol(text));
  } else if (key == "light") {
    JacdacLightSensor::level = std::stof(text);
  } else if (key == "dark") {
    JacdacLightSensor::dark.push_back({std::stoll(first), std::stoll(second)});
  } else if (key == "sensor") {
    JacdacLightSensor::readMs = std::stoul(text);
  } else {
    std::cerr << "unknown option: " << argument << "\n";
    exit(2);
  }
}

int main(int argc, char** argv) {
  Clock::ms = World::start;
  World::trial = trial;
  World::signal = signalled;
  Disk::onWrite = [] {
    Disk::writesLeft = -1;
    for (const auto& span : refused)
      if (span.first <= World::now() && World::now() < span.second) Disk::writesLeft = 0;
  };
  for (int i = 1; i < argc; i++) option(argv[i]);
  try {
    setup();
    while (true) loop();
  } catch (const Stop&) {
  }
  if (!Disk::name.empty()) World::trace("name", Disk::name);
  std::cout << "file\n" << Disk::data;
  return 0;
}
