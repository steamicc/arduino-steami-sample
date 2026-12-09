// Jumeau Arduino de l'exemple MicroPython carte/premier-programme (version en blocs de la page « Premier essai pas à pas » du wiki, docs/software/blocs/premier-essai.md).
// Affiche chaque seconde la température sur l'écran (titre « Bonjour ») et sur la console série.

#include <SteamiScreen.h>
#include <SteamiTemperature.h>

SteamiScreen ecran;
SteamiTemperature temperature;

void setup() {
  Serial.begin(115200);
  ecran.begin();
  temperature.begin();
}

void loop() {
  float t = temperature.read();
  ecran.clear();
  ecran.title("Bonjour");
  ecran.value(t, "°C");  // une décimale
  ecran.show();
  Serial.println(t);
  delay(1000);
}
