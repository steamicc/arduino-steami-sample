// Le capteur de distance VL53L1X en mode rapide : environ 26 mesures par seconde,
// jusqu'à 1,3 m environ. Jumeau de Distance.set_fast() de la bibliothèque
// MicroPython, que la bibliothèque Arduino STeaMi n'a pas (vérifié en 0.85.10) : ses
// réglages donnent environ 5 mesures par seconde, trop peu pour suivre un mobile.
//
// position-temps et ressort gardent la même copie de ce fichier et de
// distance_rapide.cpp : modifier les deux ensemble.

#ifndef DISTANCE_RAPIDE_H
#define DISTANCE_RAPIDE_H

#include <Arduino.h>
#include <SteamiDistance.h>

class DistanceRapide {
 public:
  // Règle le capteur (et le démarre au premier appel). Faux s'il ne répond pas.
  bool regler();

  // Attend la mesure suivante et rend la distance en mm, ou -1 : aussitôt si le
  // capteur ne répond pas, au rythme des mesures si rien n'est en vue, après
  // 2 secondes s'il répond sans plus mesurer.
  int lire();

 private:
  bool ecrire(uint16_t registre, const uint8_t* octets, size_t nombre);
  bool ecrire(uint16_t registre, uint8_t octet) { return ecrire(registre, &octet, 1); }
  bool relire(uint16_t registre, uint8_t* octets, size_t nombre);

  SteamiDistance _capteur;
};

#endif
