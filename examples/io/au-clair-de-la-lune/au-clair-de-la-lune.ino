// Croquis de la page du wiki « Buzzer (docs/software/arduino/explorer/son/buzzer.md) ».

const int DO = 262, RE = 294, MI = 330;  // fréquences en hertz
const int AIR[] = {DO, DO, DO, RE, MI, RE, DO, MI, RE, RE, DO};  // Au clair de la lune
const int TEMPS[] = {1, 1, 1, 1, 2, 2, 1, 1, 1, 1, 4};  // durées en temps de 300 ms

void setup() {
  Serial.begin(115200);
  Serial.println("Au clair de la lune");
  for (uint8_t i = 0; i < 11; i++) {
    tone(SPEAKER, AIR[i], TEMPS[i] * 300 - 50);  // s'arrête seul, 50 ms avant la fin du temps
    delay(TEMPS[i] * 300);                       // 50 ms de silence entre deux notes
  }
  noTone(SPEAKER);
  Serial.println("Fin");
}

void loop() {
}
