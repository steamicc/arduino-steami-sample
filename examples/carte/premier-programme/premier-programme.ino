// Affiche chaque seconde la température sur l'écran et dans la console série.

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
