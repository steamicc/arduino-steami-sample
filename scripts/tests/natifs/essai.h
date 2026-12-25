// SPDX-License-Identifier: GPL-3.0-or-later
// A tiny test runner: "program" lists the tests, "program NAME" runs one, in its own process (the
// modules keep the bridge in a static variable).
#pragma once

#include <Arduino.h>
#include <SteamiButtons.h>
#include <SteamiDaplinkBridge.h>
#include <SteamiScreen.h>

#include <iostream>
#include <map>
#include <sstream>

inline std::map<std::string, void (*)()>& tests() {
  static std::map<std::string, void (*)()> all;
  return all;
}
struct Registration {
  Registration(const char* name, void (*run)()) { tests()[name] = run; }
};
#define TEST(name)                               \
  static void name();                            \
  static Registration registration_##name(#name, name); \
  static void name()

inline void fail(int line, const std::string& what) {
  std::cout << "line " << line << ": " << what << std::endl;
  exit(1);
}
#define CHECK(condition) \
  if (!(condition)) fail(__LINE__, #condition)
template <typename A, typename B>
void checkEqual(int line, const char* what, const A& got, const B& wanted) {
  if (got == wanted) return;
  std::ostringstream out;
  out << what << "\n  got    [" << got << "]\n  wanted [" << wanted << "]";
  fail(line, out.str());
}
#define EQUAL(got, wanted) checkEqual(__LINE__, #got, got, wanted)

// The texts of a page or of a list of writes, joined by '|'.
inline std::string join(const std::vector<std::string>& texts) {
  std::string all;
  for (size_t i = 0; i < texts.size(); i++) all += (i > 0 ? "|" : "") + texts[i];
  return all;
}
inline std::string S(const char* text) { return text; }

inline SteamiScreen screen;
inline SteamiButtons buttons;

int main(int argc, char** argv) {
  if (argc < 2) {
    for (const auto& test : tests()) std::cout << test.first << "\n";
    return 0;
  }
  Clock::ms = (1ULL << 32) - 45000;  // millis() wraps early in every test
  tests().at(argv[1])();
  return 0;
}
