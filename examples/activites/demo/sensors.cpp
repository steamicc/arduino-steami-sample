// Sous-menu CAPTEURS : température, humidité, distance et lumière, mises à jour
// en continu ; MENU revient au menu (sensors.py).
//
// L'original attendait avec sleep() en bloquant la boucle ; ici, l'écran est
// redessiné toutes les 100 ms et MENU est surveillé entre deux dessins.

#include "demo.h"

static void displaySensor() {
  String lines[] = {
      "Temp: " + String(temperature.read(), 1) + " C",
      "Hum: " + String(humidity.read(), 1) + " %",
      "Dist: " + String(distance.read()) + "mm",
      "Lum: " + String(light.read()),
  };
  // Un seul bloc, aligné à gauche et centré sur la ligne la plus large et sur
  // le centre de l'écran, pour rester dans l'écran rond de la V1c. Cellules de
  // 8 px de large et textHeight() px de haut (8 sur 128 px, 16 sur 240 px) ;
  // une ligne toutes les hauteurs de cellule + 2k px (10 sur 128 px, 20 sur
  // 240 px).
  int h = screen.textHeight();
  int step = h + 2 * k();
  int widest = 0;
  for (const String& line : lines) widest = max(widest, (int)screen.textWidth(line.c_str()));
  int x = (screen.width() - widest) / 2;
  int y = screen.centerY() - (3 * step + h) / 2;
  screen.clear();
  screen.title("CAPTEURS", STEAMI_WHITE);
  for (int i = 0; i < 4; i++) {
    screen.text(lines[i].c_str(), x, y + i * step, STEAMI_WHITE);
  }
  screen.show();
}

void sensorMenu() {
  Serial.println("--- CAPTEURS ---");

  displaySensor();
  uint32_t lastDisplay = millis();
  while (!buttons.wasPressed(SteamiButton::MENU)) {
    if (millis() - lastDisplay >= 100) {
      displaySensor();
      lastDisplay = millis();
    }
    delay(10);
  }
}
