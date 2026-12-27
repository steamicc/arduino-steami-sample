// Croquis de la page du wiki « Sortie numérique (docs/software/arduino/explorer/broches/connecteur/sortie-numerique.md) ».

void setup() {
  Serial.begin(115200);
  pinMode(P0, OUTPUT);
  Serial.println("La LED de P0 clignote 10 fois");
  for (uint8_t i = 0; i < 10; i++) {
    digitalWrite(P0, HIGH);
    delay(250);
    digitalWrite(P0, LOW);
    delay(250);
  }
  Serial.println("Fin");
}

void loop() {
}
