// Croquis de la page du wiki « Timers et interruptions (docs/software/arduino/explorer/avance/timers.md) ».

// Câblage : un fil à pince crocodile sur P0, à toucher au pad GND.
volatile uint32_t fronts = 0;  // volatile : modifié dans l'interruption

// Appelée à chaque front descendant de P0, dans l'interruption.
void front() {
  fronts++;
}

void setup() {
  Serial.begin(115200);
  pinMode(P0, INPUT_PULLUP);  // P0 lit HIGH en l'air, LOW reliée à GND
  attachInterrupt(digitalPinToInterrupt(P0), front, FALLING);
  Serial.println("Relier P0 à GND, plusieurs fois, pendant 10 secondes");
  uint32_t affiches = 0;
  unsigned long debut = millis();
  while (millis() - debut < 10000) {
    uint32_t n = fronts;
    if (n != affiches) {
      affiches = n;
      Serial.print("Fronts : ");
      Serial.println(n);
    }
    delay(50);
  }
  detachInterrupt(digitalPinToInterrupt(P0));  // retire l'interruption
  Serial.print("Fronts descendants : ");
  Serial.println(fronts);
}

void loop() {
}
