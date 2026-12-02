// Croquis de la page du wiki « Microphone (docs/software/arduino/capteurs/microphone.md) ».

// Driver partagé du microphone : chaque seconde, le croquis écrit combien
// d'échantillons attendent dans l'anneau du driver et combien se sont perdus.
// Le moniteur série est réglé sur 115200 bauds. Ni LED ni buzzer.

#include <SteamiMicrophone.h>

SteamiIMP34DT05* pilote = nullptr;
uint32_t derniereLigne = 0;
uint32_t luesDepuisLaLigne = 0;
uint32_t pertesAuDemarrage = 0;  // échantillons perdus avant la première lecture

void setup() {
  Serial.begin(115200);
  pilote = steamiImp34dt05();  // démarré, calibration appliquée, ou nullptr
  if (pilote != nullptr) {
    pertesAuDemarrage = pilote->overruns();  // les pertes comptées à partir d'ici
    Serial.print("perdus au démarrage : ");
    Serial.println(pertesAuDemarrage);
  }
  derniereLigne = millis();    // la première ligne couvre une seconde entière
  if (pilote == nullptr) {
    Serial.println("Aucun son : le microphone n'envoie rien (message E10 de la bibliothèque).");
  }
}

void loop() {
  if (pilote == nullptr) {
    delay(1000);
    return;
  }

  // Vider l'anneau : une fois plein (1024 échantillons, 64 ms), le driver
  // perd les nouveaux échantillons et overruns() augmente.
  int16_t tampon[256];
  size_t n;
  while ((n = pilote->read(tampon, 256)) > 0) {
    luesDepuisLaLigne += n;
  }

  if (millis() - derniereLigne >= 1000) {
    derniereLigne = millis();
    Serial.print(pilote->available());
    Serial.print(" échantillons en attente, ");
    Serial.print(pilote->overruns() - pertesAuDemarrage);
    Serial.print(" perdus depuis setup(), ");
    Serial.print(luesDepuisLaLigne);
    Serial.println(" lus depuis la dernière ligne");
    luesDepuisLaLigne = 0;
  }
  delay(10);  // moins de 64 ms entre deux lectures de l'anneau
}
