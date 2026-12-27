// Croquis de la page du wiki « Avec le pilote IMP34DT05 (docs/software/arduino/explorer/son/microphone/pilote.md) ».

// Driver partagé du microphone : chaque seconde, le croquis écrit combien
// d'échantillons attendent dans l'anneau du driver et combien se sont perdus.
// Le moniteur série est réglé sur 115200 bauds.

#include <SteamiMicrophone.h>

SteamiIMP34DT05* pilote = nullptr;
uint32_t derniereLigne = 0;
uint32_t luesDepuisLaLigne = 0;

void setup() {
  Serial.begin(115200);
  pilote = steamiImp34dt05();  // démarré, calibration appliquée, ou nullptr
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
    Serial.print(pilote->overruns());
    Serial.print(" perdus depuis le démarrage, ");
    Serial.print(luesDepuisLaLigne);
    Serial.println(" lus depuis la dernière ligne");
    luesDepuisLaLigne = 0;
  }
  delay(10);  // moins de 64 ms entre deux lectures de l'anneau
}
