// Croquis de la page du wiki « Aller plus vite : native et viper (docs/software/arduino/explorer/avance/native-viper.md) ».

// volatile : le compilateur ne connaît pas taille à l'avance et ne peut pas
// calculer la somme à la compilation.
volatile uint32_t taille = 10000;

uint32_t somme32(uint32_t n) {
  uint32_t total = 0;
  for (uint32_t i = 0; i < n; i++) {
    total += i;
  }
  return total;
}

uint64_t somme64(uint32_t n) {
  uint64_t total = 0;
  for (uint32_t i = 0; i < n; i++) {
    total += i;
  }
  return total;
}

void setup() {
  Serial.begin(115200);
  Serial.print("Horloge du processeur : ");
  Serial.print(SystemCoreClock / 1000000);
  Serial.println(" MHz");

  unsigned long debut = micros();
  uint32_t resultat32 = somme32(taille);
  unsigned long duree = micros() - debut;
  Serial.print("32 bits : ");
  Serial.print(resultat32);
  Serial.print(" en ");
  Serial.print(duree);
  Serial.println(" µs");

  debut = micros();
  uint64_t resultat64 = somme64(taille);
  duree = micros() - debut;
  Serial.print("64 bits : ");
  Serial.print(resultat64);
  Serial.print(" en ");
  Serial.print(duree);
  Serial.println(" µs");

  // Un uint32_t s'arrête à 4 294 967 295 : au-delà, le calcul déborde.
  Serial.print("somme32(100000) : ");
  Serial.println(somme32(100000));
  Serial.print("somme64(100000) : ");
  Serial.println(somme64(100000));
}

void loop() {
}
