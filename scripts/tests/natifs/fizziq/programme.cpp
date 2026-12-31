// SPDX-License-Identifier: GPL-3.0-or-later
// Runs the whole sketch in a world made of commands read on the standard input:
//   plug N value=x service...   unplug N   set N value=x   mtu N   connect   disconnect
//   press A|UP|DOWN   run MS   and, before the first run: noradio, nohumidity, distance MM
//   id HEX   (the short identifier, nothing else)
// Prints the serial lines, "page <texts>" after each run, "ble <hex>" for each notification.
#include <iostream>
#include <sstream>

#include SKETCH

static std::string hex(const std::string& data) {
  std::string text;
  char byte[3];
  for (const unsigned char c : data) {
    snprintf(byte, sizeof(byte), "%02x", c);
    text += byte;
  }
  return text;
}

int main() {
  bool started = false;
  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream words(line);
    std::string order, word;
    words >> order;
    int n = 0;
    if (order == "plug" || order == "set") {
      words >> n;
      std::vector<uint32_t> services;
      std::map<std::string, float> values;
      while (words >> word) {
        const size_t equal = word.find('=');
        if (equal == std::string::npos)
          services.push_back(std::stoul(word, nullptr, 16));
        else
          values[word.substr(0, equal)] = std::stof(word.substr(equal + 1));
      }
      if (order == "plug")
        Jacdac.plug(n, services, values);
      else
        Jacdac.plugged.at(n).values = values;
    } else if (order == "unplug") {
      words >> n;
      Jacdac.plugged.erase(n);
    } else if (order == "mtu") {
      words >> Link::mtu;
    } else if (order == "connect" || order == "disconnect") {
      Link::connected = order == "connect";
    } else if (order == "press") {
      words >> word;
      boutons.presses[word == "A" ? SteamiButton::A
                                  : word == "UP" ? SteamiButton::UP : SteamiButton::DOWN]++;
    } else if (order == "noradio") {
      Link::radio = false;
    } else if (order == "nohumidity") {
      Sensors::humidity = false;
    } else if (order == "distance") {
      words >> Sensors::distance;
    } else if (order == "id") {
      words >> word;
      uint8_t id[JACDAC_ID_SIZE];
      for (int i = 0; i < JACDAC_ID_SIZE; i++) id[i] = std::stoul(word.substr(2 * i, 2), nullptr, 16);
      char text[5];
      idCourt(id, text);
      std::cout << text << "\n";
    } else if (order == "run") {
      words >> n;
      if (!started) {
        setup();
        started = true;
      }
      const uint32_t end = millis() + n;
      while (millis() < end) loop();
      std::cout << Serial.out;
      Serial.out.clear();
      for (const std::string& data : Link::sent) std::cout << "ble " << hex(data) << "\n";
      Link::sent.clear();
      std::cout << "watchdog " << IWatchdog.limitMs << " " << IWatchdog.longest << "\n";
      std::cout << "page " << ecran.shown << "\n";
      for (const auto& [number, device] : Jacdac.plugged)
        if (device.blinks > 0) std::cout << "blink " << number << "\n";
    }
  }
}
