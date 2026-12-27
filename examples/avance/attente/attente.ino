// Croquis de la page du wiki « Économie d'énergie (docs/software/arduino/explorer/avance/energie.md) ».

void setup() {
  Serial.begin(115200);
  Serial.println("Une seconde avec __WFI(), puis une seconde sans");
  Serial.flush();  // fin de l'envoi : la liaison série ne réveille plus le processeur

  uint32_t reveils = 0;
  unsigned long debut = millis();
  while (millis() - debut < 1000) {
    __WFI();  // arrête le processeur jusqu'à la prochaine interruption
    reveils++;
  }

  uint32_t tours = 0;
  debut = millis();
  while (millis() - debut < 1000) {
    tours++;  // le processeur tourne sans arrêt
  }

  Serial.print("Réveils avec __WFI() : ");
  Serial.println(reveils);
  Serial.print("Tours sans __WFI() : ");
  Serial.println(tours);
}

void loop() {
}
