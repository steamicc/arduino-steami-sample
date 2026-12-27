// Croquis de la page du wiki « La fréquence dominante (docs/software/arduino/explorer/son/microphone/frequence.md) ».

#include <SteamiMicrophone.h>

SteamiMicrophone micro;

void setup() {
  Serial.begin(115200);
  if (!micro.begin()) {
    Serial.print("Pas de microphone : ");
    Serial.println(micro.error());
  }
}

void loop() {
  float hz = micro.frequency();        // NAN sous 50 dB SPL
  if (isnan(hz)) {
    Serial.println("son trop faible");
  } else {
    Serial.print(hz, 0);
    Serial.println(" Hz");
  }
  delay(200);
}
