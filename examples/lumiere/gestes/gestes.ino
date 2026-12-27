// Croquis de la page du wiki « Détecter les gestes (docs/software/arduino/explorer/lumiere/gestes.md) ».

#include <SteamiGesture.h>

SteamiGesture geste;

void setup() {
  Serial.begin(115200);
  geste.begin();
}

void loop() {
  SteamiGesture::Direction direction = geste.read(200);  // NONE tout de suite si aucune main
  if (direction != SteamiGesture::NONE) {
    Serial.println(SteamiGesture::name(direction));
  }
}
