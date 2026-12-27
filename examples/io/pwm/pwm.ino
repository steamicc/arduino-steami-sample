// Croquis de la page du wiki « Sortie PWM (docs/software/arduino/explorer/broches/connecteur/pwm.md) ».

void setup() {
  Serial.begin(115200);
  analogWriteResolution(16);
  analogWriteFrequency(1000);
  Serial.println("La LED de P10 s'allume et s'éteint peu à peu");
  for (uint8_t i = 0; i < 3; i++) {
    for (long niveau = 0; niveau < 65536; niveau += 4096) {  // la LED s'allume peu à peu
      analogWrite(P10, niveau);
      delay(30);
    }
    for (long niveau = 65535; niveau >= 0; niveau -= 4096) {  // puis s'éteint peu à peu
      analogWrite(P10, niveau);
      delay(30);
    }
  }
  analogWrite(P10, 0);
  Serial.println("Fin");
}

void loop() {
}
