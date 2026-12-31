// Les capteurs à envoyer à FizziQ : ceux de la carte, et les modules Jacdac trouvés
// tout seuls. Jumeau de capteurs.py de micropython-steami-sample.
//
// FizziQ choisit les noms : il ne connaît que des grandeurs, et un canal de 0 à 5.
// Chaque module prend le premier canal libre de sa grandeur et le garde, même
// débranché. Au démarrage, les modules sont rangés par identifiant : les mêmes
// modules ont donc toujours les mêmes noms.

#ifndef CAPTEURS_H
#define CAPTEURS_H

#include <Arduino.h>
#include <SteamiJacdac.h>

#include <functional>

#include "envoi.h"

const int MODULES_MAX = 24;  // mesures de modules Jacdac
const int CARTE_MAX = 5;     // mesures de la carte
const int CONNUS_MAX = 16;   // modules branchés depuis le démarrage

// Quatre caractères, comme XA37 : ceux que montrent aussi les outils Jacdac.
void idCourt(const uint8_t id[JACDAC_ID_SIZE], char texte[5]);

// Un instrument de FizziQ : ce qu'il montre, et comment le lire
struct Capteur {
  char nom[20];  // « carte », ou « sonar XA37 »
  const Grandeur* grandeur;
  const char* unite;
  std::function<float()> lire;
  uint8_t canal = 0;
  float valeur = NAN;              // la dernière mesure, NAN si elle manque
  JacdacModule* module = nullptr;  // nullptr pour la carte
  uint8_t id[JACDAC_ID_SIZE] = {};
  float lectures[3] = {};  // les dernières du sonar
  int nbLectures = 0;
};

class Capteurs {
 public:
  // Démarre les capteurs de la carte et écoute les modules branchés.
  void begin();

  // Ajoute les modules branchés depuis le dernier appel, et refait la liste.
  void chercher();

  int nombre() const { return _nombre; }
  Capteur& operator[](int i) { return *_liste[i]; }

  bool estBranche(const Capteur& capteur) const;

  // La mesure, ou NAN. Un module débranché n'est pas interrogé.
  float mesurer(Capteur& capteur);

  // Vrai si un capteur de la carte ne répond pas
  bool capteurAbsent() const { return _absent; }

 private:
  void noterCarte(bool present, const Grandeur& grandeur, const char* unite,
                  std::function<float()> lire);
  void ajouter(const JacdacDevice& appareil);
  template <class Module>
  void noter(const JacdacDevice& appareil, uint32_t service, const char* classe, const char* nom,
             const Grandeur& grandeur, const char* unite, float (Module::*lire)(),
             float facteur = 1);

  Capteur _carte[CARTE_MAX];
  Capteur _modules[MODULES_MAX];
  Capteur* _liste[CARTE_MAX + MODULES_MAX];
  uint8_t _connus[CONNUS_MAX][JACDAC_ID_SIZE];
  int _nbCarte = 0;
  int _nbModules = 0;
  int _nbConnus = 0;
  int _nombre = 0;
  bool _absent = false;
};

#endif
