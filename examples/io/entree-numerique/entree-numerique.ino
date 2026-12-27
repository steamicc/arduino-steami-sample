// Croquis de la page du wiki « Entrée numérique (docs/software/arduino/explorer/broches/connecteur/entree-numerique.md) ».

void setup() {
  Serial.begin(115200);
  pinMode(P1, INPUT_PULLUP);
  Serial.println("Relier P1 à GND, pendant 15 secondes");
  int dernier = -1;
  unsigned long debut = millis();
  while (millis() - debut < 15000) {
    int niveau = digitalRead(P1);
    if (niveau != dernier) {
      Serial.println(niveau == LOW ? "P1 relié à GND" : "P1 en l'air");
      dernier = niveau;
    }
    delay(20);
  }
  Serial.println("Fin");
}

void loop() {
}
