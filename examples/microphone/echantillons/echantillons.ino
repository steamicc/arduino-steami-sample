// Croquis de la page du wiki « Les échantillons (docs/software/arduino/explorer/son/microphone/echantillons.md) ».

#include <SteamiMicrophone.h>

const size_t NOMBRE = 1600;            // 1600 échantillons : 100 ms de son
SteamiMicrophone micro;
int16_t tampon[NOMBRE];                // 3200 octets de mémoire vive

void setup() {
  Serial.begin(115200);
}

void loop() {
  size_t n = micro.readInto(tampon, NOMBRE);  // bloque 100 ms
  if (n == 0) {
    Serial.print("Pas de microphone : ");
    Serial.println(micro.error());
  } else {
    int16_t mini = tampon[0];
    int16_t maxi = tampon[0];
    for (size_t i = 1; i < n; i++) {
      if (tampon[i] < mini) mini = tampon[i];
      if (tampon[i] > maxi) maxi = tampon[i];
    }
    Serial.print(n);
    Serial.print(" échantillons, de ");
    Serial.print(mini);
    Serial.print(" à ");
    Serial.println(maxi);
  }
  delay(1000);
}
