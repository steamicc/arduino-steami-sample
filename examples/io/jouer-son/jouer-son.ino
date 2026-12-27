// Croquis de la page du wiki « Jouer un son (docs/software/arduino/apprendre/premiers-programmes/son.md) ».

// Joue une note tant que le bouton A est appuyé.
void setup() {
  pinMode(A_BUTTON, INPUT_PULLUP);
}

void loop() {
  if (digitalRead(A_BUTTON) == LOW) {
    tone(SPEAKER, 440);  // la 440 Hz
  } else {
    noTone(SPEAKER);
  }
}
