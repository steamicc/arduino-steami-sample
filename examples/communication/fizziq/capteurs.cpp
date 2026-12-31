#include "capteurs.h"

#include <SteamiAccelerometer.h>
#include <SteamiDistance.h>
#include <SteamiHumidity.h>
#include <SteamiPressure.h>
#include <SteamiTemperature.h>

const float G = 9.81;         // m/s² pour 1 g
const float SONAR_MAX = 4000;  // mm ; au-delà, le sonar n'a pas reçu d'écho

static SteamiDistance distanceCarte;
static SteamiAccelerometer acceleration;
static SteamiTemperature temperature;
static SteamiHumidity humidite;
static SteamiPressure pression;

void idCourt(const uint8_t id[JACDAC_ID_SIZE], char texte[5]) {
  uint32_t h = 0x811C9DC5;
  for (size_t i = 0; i < JACDAC_ID_SIZE; i++) {
    h = (h * 0x1000193) ^ id[i];
  }
  h = (h ^ (h >> 30)) & 0x3FFFFFFF;
  texte[0] = 'A' + h % 26;
  texte[1] = 'A' + h / 26 % 26;
  texte[2] = '0' + h / 676 % 10;
  texte[3] = '0' + h / 6760 % 10;
  texte[4] = '\0';
}

void Capteurs::begin() {
  noterCarte(distanceCarte.begin(), DISTANCE, "mm", [] {
    int mm = distanceCarte.read();
    return mm < 0 ? NAN : (float)mm;  // -1 : pas de mesure
  });
  noterCarte(acceleration.begin(), ACCELERATION, "m/s2",
             [] { return acceleration.strength() * G; });
  noterCarte(temperature.begin(), TEMPERATURE, "°C", [] { return temperature.read(); });
  noterCarte(humidite.begin(), HUMIDITE, "%", [] { return humidite.read(); });
  noterCarte(pression.begin(), PRESSION, "hPa", [] { return pression.read(); });

  // Attendre toutes les annonces, deux par seconde pour chaque module : les canaux suivent
  // ainsi les identifiants, et non l'ordre d'arrivée, qui change à chaque démarrage.
  Jacdac.start();
  uint32_t debut = millis();
  while (millis() - debut < 1500) {
    Jacdac.poll();
    delay(20);
  }
  chercher();
}

void Capteurs::noterCarte(bool present, const Grandeur& grandeur, const char* unite,
                          std::function<float()> lire) {
  if (!present) {
    _absent = true;
    return;
  }
  Capteur& capteur = _carte[_nbCarte++];
  snprintf(capteur.nom, sizeof(capteur.nom), "carte");
  capteur.grandeur = &grandeur;
  capteur.unite = unite;
  capteur.lire = lire;
}

void Capteurs::chercher() {
  Jacdac.poll();
  {
    JacdacBus::Guard garde(Jacdac);  // la table des modules ne change pas pendant la lecture
    for (size_t i = 0; i < Jacdac.deviceCount(); i++) {  // par ordre d'identifiant
      const JacdacDevice& appareil = Jacdac.device(i);
      bool connu = false;
      for (int k = 0; k < _nbConnus; k++) {
        connu = connu || memcmp(_connus[k], appareil.id, JACDAC_ID_SIZE) == 0;
      }
      if (!connu && _nbConnus < CONNUS_MAX) {
        memcpy(_connus[_nbConnus++], appareil.id, JACDAC_ID_SIZE);
        ajouter(appareil);
      }
    }
  }
  _nombre = 0;
  for (int i = 0; i < _nbModules; i++) {
    _liste[_nombre++] = &_modules[i];
  }
  // Un module remplace le capteur de la carte qui mesure la même grandeur.
  for (int i = 0; i < _nbCarte; i++) {
    bool remplace = false;
    for (int k = 0; k < _nbModules; k++) {
      remplace = remplace || _modules[k].grandeur == _carte[i].grandeur;
    }
    if (!remplace) {
      _liste[_nombre++] = &_carte[i];
    }
  }
}

// Pour chaque service Jacdac : son numéro, la classe du module, le nom à l'écran, la grandeur
// de FizziQ, l'unité à l'écran, la méthode et le facteur vers cette unité. Ce que FizziQ ne
// connaît pas part en « Analogique », sans unité : la lumière aussi, car il l'attend en lux et
// le module donne un pourcentage.
void Capteurs::ajouter(const JacdacDevice& appareil) {
  noter(appareil, 0x141A6B8A, "JacdacSonarSensor", "sonar", DISTANCE, "mm",
        &JacdacSonarSensor::distance, 10);
  noter(appareil, 0x17DC9A1C, "JacdacSolarSensor", "lumière", ANALOGIQUE, "%",
        &JacdacSolarSensor::lightLevel);
  noter(appareil, 0x1D4AA3B3, "JacdacMoistureSensor", "sol", HUMIDITE, "%",
        &JacdacMoistureSensor::moisture);
  noter(appareil, 0x1421BAC7, "JacdacEnvSensor", "air", TEMPERATURE, "°C",
        &JacdacEnvSensor::temperature);
  noter(appareil, 0x16C810B8, "JacdacEnvSensor", "air", HUMIDITE, "%",
        &JacdacEnvSensor::humidity);
  noter(appareil, 0x1F140409, "JacdacAccelerometer", "accéléro", ACCELERATION, "m/s2",
        &JacdacAccelerometer::strength, G);
  noter(appareil, 0x12FE180F, "JacdacMagnetSensor", "aimant", ANALOGIQUE, "%",
        &JacdacMagnetSensor::strength);
  noter(appareil, 0x10FA29C9, "JacdacRotaryButton", "molette", ANALOGIQUE, "crans",
        &JacdacRotaryButton::position);
  noter(appareil, 0x1F274746, "JacdacSlider", "curseur", ANALOGIQUE, "%",
        &JacdacSlider::position);
  noter(appareil, 0x1E9778C5, "JacdacPhSensor", "pH", ANALOGIQUE, "", &JacdacPhSensor::ph);
}

template <class Module>
void Capteurs::noter(const JacdacDevice& appareil, uint32_t service, const char* classe,
                     const char* nom, const Grandeur& grandeur, const char* unite,
                     float (Module::*lire)(), float facteur) {
  if (appareil.index(service) < 0 || _nbModules == MODULES_MAX) {
    return;
  }
  int canal = 0;  // le premier que n'a aucun module de cette grandeur
  for (int i = 0; i < _nbModules; i++) {
    if (_modules[i].grandeur == &grandeur) {
      canal++;  // les canaux sont donnés dans l'ordre et jamais rendus
    }
  }
  if (canal == CANAUX) {
    return;  // FizziQ n'a que six canaux par grandeur
  }
  // Réserver ce module-là à l'objet, comme le fait choose(). Un numéro négatif n'est jamais
  // pris au hasard. L'objet sert jusqu'à l'arrêt de la carte.
  int numero = -_nbConnus;
  Module* module = new Module(numero);
  Jacdac.hold(appareil.id, classe, numero);

  Capteur& capteur = _modules[_nbModules++];
  char id[5];
  idCourt(appareil.id, id);
  snprintf(capteur.nom, sizeof(capteur.nom), "%s %s", nom, id);
  capteur.grandeur = &grandeur;
  capteur.unite = unite;
  capteur.lire = [module, lire, facteur] { return (module->*lire)() * facteur; };
  capteur.canal = canal;
  capteur.module = module;
  memcpy(capteur.id, appareil.id, JACDAC_ID_SIZE);
}

bool Capteurs::estBranche(const Capteur& capteur) const {
  JacdacBus::Guard garde(Jacdac);
  return capteur.module == nullptr || Jacdac.find(capteur.id) != nullptr;
}

float Capteurs::mesurer(Capteur& capteur) {
  float valeur = estBranche(capteur) ? capteur.lire() : NAN;
  if (capteur.module != nullptr && capteur.grandeur == &DISTANCE) {
    if (valeur > SONAR_MAX) {
      valeur = NAN;
    }
    if (!isnan(valeur)) {
      // Le sonar saute d'une lecture à l'autre : garder celle du milieu des trois dernières,
      // la plus grande tant qu'il n'y en a que deux.
      float* l = capteur.lectures;
      l[0] = l[1];
      l[1] = l[2];
      l[2] = valeur;
      capteur.nbLectures = min(capteur.nbLectures + 1, 3);
      if (capteur.nbLectures == 2) {
        valeur = max(l[1], l[2]);
      } else if (capteur.nbLectures == 3) {
        valeur = max(min(l[0], l[1]), min(max(l[0], l[1]), l[2]));
      }
    }
  }
  capteur.valeur = valeur;
  return valeur;
}
