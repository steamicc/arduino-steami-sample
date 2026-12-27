// Croquis de la page du wiki « LEDs (docs/software/arduino/explorer/led-boutons/leds.md) ».

const char* noms[] = {"rouge", "vert", "bleu", "jaune", "cyan", "magenta", "blanc"};
const uint8_t canaux[][3] = {
  {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 0}, {0, 1, 1}, {1, 0, 1}, {1, 1, 1}};

void setup() {
  Serial.begin(115200);
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);
  for (uint8_t i = 0; i < 7; i++) {
    Serial.println(noms[i]);
    digitalWrite(LED_RED, canaux[i][0] ? HIGH : LOW);
    digitalWrite(LED_GREEN, canaux[i][1] ? HIGH : LOW);
    digitalWrite(LED_BLUE, canaux[i][2] ? HIGH : LOW);
    delay(800);
  }
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_BLUE, LOW);
  Serial.println("Fin");
}

void loop() {
}
