// Croquis de la page du wiki « Compter des claquements (docs/software/arduino/explorer/son/microphone/claquements.md) ».

#include <SteamiMicrophone.h>

SteamiMicrophone micro;
int claquements = 0;
bool fort = false;

void setup() {
  Serial.begin(115200);
  micro.setWindow(20);                 // une fenêtre courte, pour un son bref
  if (!micro.begin()) {
    Serial.print("Pas de microphone : ");
    Serial.println(micro.error());
  }
}

void loop() {
  if (micro.levelReady()) {
    bool maintenant = micro.isLoud(70);  // régler le seuil selon le bruit de la pièce
    if (maintenant && !fort) {
      claquements++;
      Serial.print("Claquement ");
      Serial.println(claquements);
    }
    fort = maintenant;
  }
  delay(5);
}
