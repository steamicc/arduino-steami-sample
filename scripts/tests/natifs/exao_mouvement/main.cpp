// SPDX-License-Identifier: GPL-3.0-or-later
// Runs one sketch (SKETCH) on the simulated world. See scripts/tests/exao_mouvement.py.
//
//   program run    reads a scenario ("key values..." lines) and prints what the sketch did
//   program calc   reads one series per line ("n t1 d1 t2 d2...") and prints the result of the
//                  calculation of the sketch (CALC: 1 position-temps, 2 ressort)
#include <iostream>
#include <sstream>

#include "World.h"
#include SKETCH

#if CALC
static void calculate() {
  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream in(line);
    int n = 0;
    in >> n;
    std::vector<int> ts(n), ds(n);
    for (int i = 0; i < n; i++) in >> ts[i] >> ds[i];
#if CALC == 1
    const Trajet r = analyser(ts.data(), ds.data(), n);
    printf("%s;%d;%d;%d;%d;%d\n", r.reponse, r.variation, r.t20, r.x20, r.t80, r.x80);
#else
    const Periode r = periode(ts.data(), ds.data(), n);
    printf("%.17g;%d\n", r.duree, r.nombre);
#endif
    fflush(stdout);
  }
}
#endif

template <typename T>
static std::vector<T> values(std::istringstream& in) {
  std::vector<T> all;
  T value;
  while (in >> value) all.push_back(value);
  return all;
}

static std::vector<World::Span> spans(std::istringstream& in) {
  std::vector<World::Span> all;
  World::Span span;
  while (in >> span.from >> span.to) all.push_back(span);
  return all;
}

static void run() {
  uint64_t limit = 60000;
  uint64_t repair = UINT64_MAX;  // time when the disk accepts the writes again
  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream in(line);
    std::string key;
    in >> key;
    if (key == "start") in >> World::start;
    else if (key == "limit") in >> limit;
    else if (key == "presses") World::presses = values<uint64_t>(in);
    else if (key == "screen_ms") in >> World::screenMs;
    else if (key == "width") in >> World::width;
    else if (key == "write_ms") in >> Disk::writeMs;
    else if (key == "writes_left") in >> Disk::writesLeft;
    else if (key == "repair") in >> repair;
    else if (key == "disk") in >> Disk::works;
    else if (key == "file") {
      std::string row;
      while (in >> row) Disk::data += row + "\n";
    }
    else if (key == "sensor") in >> World::sensor;
    else if (key == "distances") World::distances = values<int>(in);
    else if (key == "statuses") World::statuses = values<int>(in);
    else if (key == "polarity") in >> World::polarity;
    else if (key == "silences") World::silences = spans(in);
    else if (key == "silence_ms") in >> World::silenceMs;
    else if (key == "stops") World::stops = spans(in);
    else if (key == "force") {
      World::Force force;
      in >> force.until >> force.x >> force.y >> force.z;
      World::forces.push_back(force);
    }
    else if (key == "missing") World::missing = values<int>(in);
    else if (key == "slow_read") in >> World::slowRead >> World::slowMs;
    else {
      fprintf(stderr, "unknown key %s\n", key.c_str());
      exit(2);
    }
  }
  Clock::ms = World::start;
  Disk::onWrite = [&] {
    if (World::now() >= repair) Disk::writesLeft = -1;
  };
  setup();
  while (World::now() < limit) loop();

  for (const Page& page : pages) {
    printf("page");
    for (const std::string& text : page) printf("\t%s", text.c_str());
    printf("\n");
  }
  for (const std::string& text : World::registers) printf("register\t%s\n", text.c_str());
  printf("shift\t%d\nmeasures\t%d\nreads", World::shift, World::measures);
  for (uint64_t ms : World::accelReads) printf("\t%d", static_cast<int>(ms));
  printf("\nname\t%s\nwrites\t%d\nconsole\t%d\n", Disk::name.c_str(),
         static_cast<int>(Disk::writes.size()), static_cast<int>(console_text().size()));
  fwrite(console_text().data(), 1, console_text().size(), stdout);
  fwrite(Disk::data.data(), 1, Disk::data.size(), stdout);
}

int main(int, char** argv) {
#if CALC
  if (std::string(argv[1]) == "calc") {
    calculate();
    return 0;
  }
#endif
  (void)argv;
  run();
  return 0;
}
