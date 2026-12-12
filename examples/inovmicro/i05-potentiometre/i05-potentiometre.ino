// Fiche I-Novmicro : contrôler avec un potentiomètre.
//
// D'après la fiche Contrôler avec un potentiomètre du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM, CC BY-SA 4.0.
// Jumeau du programme MicroPython i05-potentiometre de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i05-potentiometre
//
// Règle la luminosité d'une LED externe avec un potentiomètre : la valeur lue sur P3 (0 à 65535)
// devient directement le rapport cyclique d'un signal PWM de 1 kHz sur P10, mis à jour toutes les
// 20 ms. La valeur lue s'écrit aussi sur la console série (115200 bauds), cinq fois par seconde :
//   32768
// Sans le montage, le croquis tourne sans erreur (une entrée libre donne une valeur qui flotte).
//
// Lecture et écriture sont réglées sur 16 bits (analogReadResolution, analogWriteResolution), et
// analogWriteFrequency(1000) fixe 1 kHz comme le programme MicroPython : la valeur passe telle
// quelle d'une échelle à l'autre.
//
// Matériel : un potentiomètre dont les extrémités sont reliées à 3V3 et à GND et dont le curseur
// (la broche du milieu) va sur P3, et une LED en série avec une résistance de 330 ohms, entre P10
// (anode) et GND (cathode), avec un adaptateur pour connecteur edge. Même montage sur toutes les
// révisions. Ne jamais dépasser 3,3 V sur une broche.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

const uint32_t PAUSE = 20;               // millisecondes entre deux lectures
const uint8_t TOURS_PAR_AFFICHAGE = 10;  // une ligne sur la console tous les 10 tours, soit toutes les 200 ms

uint32_t tour = 0;

void setup() {
  Serial.begin(115200);
  analogReadResolution(16);
  analogWriteResolution(16);
  analogWriteFrequency(1000);
  analogWrite(P10, 0);
}

void loop() {
  int valeur = analogRead(P3);  // 0 à 65535
  analogWrite(P10, valeur);     // même échelle : transfert direct
  if (tour % TOURS_PAR_AFFICHAGE == 0) {
    Serial.println(valeur);
  }
  tour++;
  delay(PAUSE);
}
