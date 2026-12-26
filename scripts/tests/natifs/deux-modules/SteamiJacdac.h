// SPDX-License-Identifier: GPL-3.0-or-later
// Fake Jacdac modules: Env Sensor, Light Sensor, Servo, Power, and the parts of the bus that the
// sketches use. The objects take and give back their module as JacdacBus::claim() and
// JacdacModule::bind() of STeaMi 0.85.12 do: number n first gets the n-th module of its kind in the
// order of the identifiers; once its module is gone, it takes the first free one.
#pragma once

#include <Arduino.h>

#include <map>

constexpr uint8_t JACDAC_ID_SIZE = 8;
constexpr uint8_t JACDAC_MAX_SERVICES = 8;
constexpr long JACDAC_GONE_MS = 2000;      // an unplugged module is still known for that long
constexpr long JACDAC_ANNOUNCE_MS = 500;   // a module that answers again is no longer `mute` then

inline std::string fullId(const std::string& name) { return name + std::string(16 - name.size(), '0'); }

inline void jacdacHexId(const uint8_t id[JACDAC_ID_SIZE], char out[2 * JACDAC_ID_SIZE + 1]) {
  for (int i = 0; i < JACDAC_ID_SIZE; i++) sprintf(out + 2 * i, "%02x", id[i]);
}

// The modules of the world.
struct Modules {
  struct Sensor {
    Periods plugged;
    Steps values;               // of an Env Sensor
    long replacedAt = -1;       // from then on, another module is plugged instead
    std::string replacement;
  };
  static inline std::map<std::string, Sensor> sensors;
  static inline std::map<std::string, Periods> absent;  // "servo", "power"
  static inline Periods silent;                         // the sensors are there but do not answer
  static inline std::vector<std::pair<std::string, Periods>> status;  // of the Power module
  static inline std::vector<long> overloads;
  static inline Steps lamp;        // direction of the light, degrees
  static inline float arm = 90;    // real direction of the panel
  static inline float held = NAN;  // angle the Servo module holds at start
  static inline bool heldMute = false;  // it does not tell it
  static inline bool unnoticed = false;  // the library does not see the restarts of that module

  static bool there(const std::string& name) { return !World::in(absent[name]); }
  static bool known(const std::string& name) {
    for (const auto& period : absent[name])
      if ((period.first > 0 ? period.first + JACDAC_GONE_MS : 0) <= World::now() &&
          World::now() < period.second)
        return false;
    return true;
  }
  // Identifiers of the sensors on the bus, sorted, with the name of their place in the world.
  static std::map<std::string, std::string> present() {
    std::map<std::string, std::string> found;
    for (const auto& [name, sensor] : sensors) {
      if (!World::in(sensor.plugged)) continue;
      const bool other = sensor.replacedAt >= 0 && World::now() >= sensor.replacedAt;
      found[fullId(other ? sensor.replacement : name)] = name;
    }
    return found;
  }
  // The left sensor is the first one; the right one looks to the large angles.
  static float light(const std::string& name) {
    if (World::in(silent)) return NAN;
    const float side = name == sensors.begin()->first ? -20 : 20;
    const float angle = (World::at(lamp) - arm - side) * static_cast<float>(M_PI) / 180;
    return 80 * max(0.0f, cosf(angle));
  }
};

class FakeSensor {
 public:
  explicit FakeSensor(int number) : _number(number) {}
  FakeSensor(const FakeSensor&) = delete;

  String deviceId() { return bind() ? String(_id) : String(); }

 protected:
  std::string _id;

  bool bind() {
    const auto present = Modules::present();
    if (present.count(_id)) return true;
    std::string pick, firstFree;
    int candidate = 0;
    for (const auto& [id, name] : present) {
      const auto holder = holders.find(id);
      if (holder == holders.end()) {
        if (firstFree.empty()) firstFree = id;
        if (!_boundOnce && candidate == _number) pick = id;
      } else if (holder->second == _number) {
        pick = id;
        break;
      }
      candidate++;
    }
    if (pick.empty()) pick = firstFree;
    if (!_id.empty()) holders.erase(_id);
    _id = pick;
    if (pick.empty()) return false;
    holders[pick] = _number;
    _boundOnce = true;
    return true;
  }
  std::string place() const { return Modules::present().at(_id); }

 private:
  static inline std::map<std::string, int> holders;
  int _number;
  bool _boundOnce = false;
};

class JacdacEnvSensor : public FakeSensor {
 public:
  explicit JacdacEnvSensor(int number = 0) : FakeSensor(number) {}
  float temperature() {
    World::log("read", "");
    const float value = bind() ? World::at(Modules::sensors[place()].values) : NAN;
    Clock::ms += World::readMs;
    return value;
  }
};

class JacdacLightSensor : public FakeSensor {
 public:
  explicit JacdacLightSensor(int number = 0) : FakeSensor(number) {}
  float lightLevel() { return bind() ? Modules::light(place()) : NAN; }
};

struct JacdacDevice {
  uint8_t id[JACDAC_ID_SIZE];
  uint32_t services[JACDAC_MAX_SERVICES];
  uint8_t serviceCount;
  uint16_t generation;
  bool mute;
};

// The bus: another module, then the Servo module with its two outputs.
class FakeBus {
 public:
  static constexpr uint32_t SERVO = 0x12FC9103;

  struct Guard {
    explicit Guard(FakeBus& bus) : _bus(bus) { _bus._busy++; }
    ~Guard() { _bus._busy--; }
    FakeBus& _bus;
  };

  size_t deviceCount() {
    follow();
    return Modules::known("servo") ? 2 : 1;
  }
  const JacdacDevice& device(size_t i) {
    check(_busy > 0, "the list of the modules is read without a Guard");
    return i == 0 ? _other : _servo;
  }

  bool get(const JacdacDevice& d, uint8_t index, uint16_t reg, uint8_t* out, uint8_t& len) {
    check(&d == &_servo && index == 1, "get() of another service");
    if (Modules::heldMute || !Modules::there("servo")) return noAnswer();
    if (reg == 0x01) {
      check(len >= 1, "buffer");
      len = 1;
      out[0] = _on;
      return true;
    }
    check(reg == 0x02 && len == 4, "register");
    const int32_t raw = static_cast<int32_t>((isnan(Modules::held) ? 0 : Modules::held) * 65536);
    memcpy(out, &raw, 4);
    return true;
  }

  bool set(const JacdacDevice& d, uint8_t index, uint16_t reg, const uint8_t* payload, uint8_t len) {
    check(&d == &_servo && index == 1, "set() of another service");
    follow();
    if (!Modules::there("servo")) return noAnswer();
    if (reg == 0x02) {
      check(len == 4, "length of the angle");
      int32_t raw;
      memcpy(&raw, payload, 4);
      _asked = raw / 65536.0f;
      World::log("angle", std::to_string(raw / 65536));
    } else {
      check(reg == 0x01 && len == 1 && payload[0] == 1, "register");
      check(!isnan(_asked), "the output is switched on before its angle");
      World::log("on", "");
      _on = true;
    }
    if (_on) Modules::arm = _asked;
    return true;
  }

 private:
  int _busy = 0;
  JacdacDevice _other = {{0xaa}, {0x17DC9A1C}, 1, 1, false};
  JacdacDevice _servo = {{0x5e}, {SERVO, SERVO}, 2, 2, false};
  long _announced = 0;
  bool _on = false;
  bool _started = false;
  bool _wasThere = true;
  float _asked = NAN;

  static void check(bool right, const char* what) {
    if (right) return;
    fprintf(stderr, "misuse of the Jacdac bus: %s\n", what);
    exit(3);
  }
  bool noAnswer() {
    Clock::ms += _servo.mute ? 30 : 90;  // one try, or three
    _servo.mute = true;
    return false;
  }
  // The announces of the Servo module, and its restart when it is plugged back: outputs off.
  void follow() {
    if (!_started) {
      _started = true;
      _on = !isnan(Modules::held);
    }
    const bool there = Modules::there("servo");
    if (there && !_wasThere) {
      if (!Modules::unnoticed) _servo.generation++;
      _on = false;
      _asked = NAN;
    }
    _wasThere = there;
    if (there && World::now() / JACDAC_ANNOUNCE_MS != _announced) {
      _announced = World::now() / JACDAC_ANNOUNCE_MS;
      _servo.mute = false;
    }
  }
};
inline FakeBus Jacdac;
using JacdacBus = FakeBus;

class JacdacServo {
 public:
  explicit JacdacServo(int = 0, int = 1) {}
  String deviceId() { return Modules::known("servo") ? String(fullId("5e")) : String(); }
};

class JacdacPowerModule {
 public:
  bool isConnected() { return Modules::known("power"); }
  String status() {
    if (!Modules::there("power")) return String();
    for (const auto& [name, periods] : Modules::status)
      if (World::in(periods)) return String(name == "none" ? "" : name);
    return String("POWERING");
  }
  bool wasOverloaded() {  // the overloads are heard from the first call only
    const long since = _seen;
    _seen = World::now() + 1;
    for (const long at : Modules::overloads)
      if (since >= 0 && since <= at && at <= World::now()) return true;
    return false;
  }

 private:
  long _seen = -1;
};
