// Croquis de la page du wiki « Attendre un appui (docs/software/arduino/explorer/led-boutons/boutons/attendre.md) ».

#include <SteamiButtons.h>

SteamiButtons boutons;

const SteamiButton liste[] = {SteamiButton::A, SteamiButton::B, SteamiButton::MENU,
                              SteamiButton::UP, SteamiButton::DOWN,
                              SteamiButton::LEFT, SteamiButton::RIGHT};
const char* noms[] = {"A", "B", "MENU", "HAUT", "BAS", "GAUCHE", "DROITE"};

void setup() {
  Serial.begin(115200);
  boutons.begin();
  Serial.println("Appuyer sur un bouton (MENU pour finir)");
}

void loop() {
  SteamiButton bouton = boutons.waitForPress(10000);
  if (bouton == SteamiButton::NONE) {
    Serial.println("Aucun appui depuis 10 s : fin");
    while (true) {
      delay(1000);
    }
  }
  for (uint8_t i = 0; i < 7; i++) {
    if (bouton == liste[i]) {
      Serial.print("Bouton ");
      Serial.println(noms[i]);
    }
  }
  if (bouton == SteamiButton::MENU) {
    Serial.println("MENU : fin");
    while (true) {
      delay(1000);
    }
  }
}
