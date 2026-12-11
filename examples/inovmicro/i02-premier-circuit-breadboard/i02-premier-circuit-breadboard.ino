// Fiche I-Novmicro : construire un premier circuit sur breadboard.
//
// D'après la fiche Construire un premier circuit sur breadboard du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM, CC BY-SA 4.0.
// Jumeau du programme MicroPython i02-premier-circuit-breadboard de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i02-premier-circuit-breadboard
//
// Allume chacune des trois LED externes à tour de rôle pendant une seconde (rouge, orange,
// verte), puis recommence, sans fin. Sans le montage, le croquis tourne sans rien allumer et
// sans erreur.
//
// Matériel : une breadboard, trois LED (rouge, orange, verte), chacune en série avec une
// résistance de 330 ohms (anode côté broche, cathode côté GND), et des fils de connexion, sur le
// connecteur edge (adaptateur edge breakout) :
//   LED rouge    P6
//   LED orange   P7
//   LED verte    P8
//   Masse        GND de la carte, reliée à la cathode de chaque LED
// Même montage sur toutes les révisions. La sortie fournit 3,3 V : ne jamais brancher une LED
// sans résistance.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

const uint32_t DELAI = 1000;  // durée en millisecondes pendant laquelle chaque LED reste allumée
const uint8_t BROCHES[] = {P6, P7, P8};

void setup() {
  for (uint8_t broche : BROCHES) {
    pinMode(broche, OUTPUT);
    digitalWrite(broche, LOW);
  }
}

void loop() {
  for (uint8_t broche : BROCHES) {
    digitalWrite(broche, HIGH);
    delay(DELAI);
    digitalWrite(broche, LOW);
  }
}
