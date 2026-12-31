// Envoi de mesures à FizziQ, par USB et par Bluetooth. Jumeau de fizziq.py de
// micropython-steami-sample.
//
// Protocole publié par FizziQ : https://github.com/Chris-FizziQ/FizziQ-Arduino
// (licence MIT).
//
//   Envoi envoi;
//   envoi.begin("STEAMI");           // nom Bluetooth : FizziQ Arduino -STEAMI
//   envoi.envoyer(DISTANCE, 250);    // en mm, affiché « Distance »
//   envoi.envoyer(DISTANCE, 400, 1); // canal 1, affiché « Distance (1) »
//   envoi.expedier();                // par Bluetooth, les mesures partent ici
//
// FizziQ Web lit toute ligne qui contient « : » comme une mesure : le croquis ne
// doit rien écrire d'autre avec ce signe sur le port série.

#ifndef ENVOI_H
#define ENVOI_H

#include <Arduino.h>

const int CANAUX = 6;       // de 0 à 5
const int BLOC = 10;        // octets d'une mesure en Bluetooth
const int BLOCS_MAX = 23;   // mesures par envoi, au plus : 231 octets
const int ATTENTE_MAX = 40; // mesures gardées entre deux appels à expedier()

struct Grandeur {
  uint8_t numero;     // en Bluetooth
  const char* code;   // par USB
  uint8_t decimales;  // par USB
  const char* nom;    // affiché par FizziQ Web
};

extern const Grandeur TEMPERATURE;   // °C
extern const Grandeur PRESSION;      // hPa
extern const Grandeur HUMIDITE;      // %
extern const Grandeur DISTANCE;      // mm
extern const Grandeur ACCELERATION;  // m/s²
extern const Grandeur ANALOGIQUE;    // sans unité

// Le nom que montre FizziQ : « Distance », puis « Distance (1) » à « Distance (5) ».
void nomAffiche(const Grandeur& grandeur, uint8_t canal, char* texte, size_t taille);

class Envoi {
 public:
  // Rend la carte visible en Bluetooth. Faux sans pile radio : l'USB marche quand même.
  bool begin(const char* nom);

  // À appeler à chaque tour de loop() : traite les échanges Bluetooth.
  void poll();

  // Vrai si un appareil est relié par Bluetooth.
  bool estConnecte() const { return _connecte; }

  // Écrit la mesure sur le port série, et la garde pour expedier().
  void envoyer(const Grandeur& grandeur, float valeur, uint8_t canal = 0);

  // Envoie par Bluetooth les mesures données à envoyer() depuis le dernier appel,
  // groupées : chaque envoi peut faire attendre plusieurs dizaines de millisecondes.
  void expedier();

 private:
  bool _radio = false;
  bool _connecte = false;
  int _parEnvoi = BLOCS_MAX;  // mesures que l'appareil relié accepte par envoi
  int _nombre = 0;
  uint8_t _blocs[ATTENTE_MAX][BLOC];
};

#endif
