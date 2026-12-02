// Croquis de la page du wiki « Entrées et sorties (docs/software/arduino/io.md) ».

void setup() {
  Serial.begin(115200);
  analogReadResolution(16);
  for (uint8_t i = 0; i < 20; i++) {
    int brut = analogRead(P2);
    Serial.print(brut);
    Serial.print("  ");
    Serial.print(brut * 3.3 / 65535, 2);
    Serial.println(" V");
    delay(500);
  }
  Serial.println("Fin");
}

void loop() {
}
