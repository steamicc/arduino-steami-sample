// Jumeau Arduino de l'exemple MicroPython communication/console (version en blocs de la page « Communication » du wiki, docs/software/blocs/communication.md).
// Écrit « Bonjour ! » dans la console, puis envoie chaque seconde la température au graphe de Vittascience.

#include <SteamiTemperature.h>

SteamiTemperature temperature;

void setup() {
  Serial.begin(115200);
  temperature.begin();
  Serial.println("Bonjour !");
}

void loop() {
  Serial.println("@Graph:Température:" + String(temperature.read()) + "|");
  delay(50);
  delay(1000);
}
