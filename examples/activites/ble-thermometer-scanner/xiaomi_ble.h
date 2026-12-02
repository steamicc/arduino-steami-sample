// Décodage des annonces BLE des thermo-hygromètres Xiaomi LYWSD03MMC.
//
// Portage du module xiaomi_ble.py de micropython-steami-sample. Formats du
// micrologiciel pvvx (https://github.com/pvvx/ATC_MiThermometer) : « custom »
// (pvvx), « atc1441 » et BTHome v2 non chiffré. Le micrologiciel Xiaomi
// d'origine (MiBeacon, chiffré) est seulement signalé.

#pragma once

#include <stdint.h>

struct MesureXiaomi {
  const char* format;                     // "pvvx", "atc1441", "bthome" ou "mibeacon"
  char mac[18];                           // vide en BTHome : prendre l'adresse BLE
  float temperature;                      // °C, NAN si la trame ne la donne pas
  float humidite;                         // % HR, NAN si absente
  float batterie;                         // %, NAN si absente
  float tension;                          // V, NAN si absente
};

// Vrai si la trame (annonce et réponse de scan) vient d'un thermomètre lisible
// ou d'un Xiaomi d'origine (m.format vaut alors "mibeacon" et rien n'est lu).
bool decoderXiaomi(const uint8_t* trame, int n, MesureXiaomi& m);
