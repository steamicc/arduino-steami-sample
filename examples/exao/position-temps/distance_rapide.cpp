// Le capteur de distance en mode rapide (voir distance_rapide.h).
//
// Les valeurs écrites par regler() viennent du fichier VL53L1X_api.c du pilote
// « VL53L1X ULD » de STMicroelectronics (VL53L1X_SetTimingBudgetInMs() et
// VL53L1X_SetDistanceMode()), publié sous double licence et utilisé ici sous la
// licence BSD :
//
// Copyright (c) 2017, STMicroelectronics - All Rights Reserved
//
// License terms: BSD 3-clause "New" or "Revised" License.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice, this
// list of conditions and the following disclaimer.
//
// 2. Redistributions in binary form must reproduce the above copyright notice,
// this list of conditions and the following disclaimer in the documentation
// and/or other materials provided with the distribution.
//
// 3. Neither the name of the copyright holder nor the names of its contributors
// may be used to endorse or promote products derived from this software
// without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
// AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
// IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
// DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
// FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
// DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
// SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
// CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
// OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#include "distance_rapide.h"

#include <SteamiBoard.h>

namespace {

const uint32_t PERIODE_MS = 38;        // 33 ms de mesure, 5 ms de marge
const uint32_t ATTENTE_MAX_MS = 2000;  // sans nouvelle mesure : le capteur ne mesure plus

// Registres que la bibliothèque ne nomme pas.
const uint16_t REG_BOUCLE_TENSION = 0x0008;
const uint16_t REG_DEPART_TENSION = 0x000B;
const uint16_t REG_DUREE_PHASE = 0x004B;
const uint16_t REG_DUREES = 0x005E;  // durée A (2 octets), période A, durée B (2 octets), période B
const uint16_t REG_PHASE_MAX = 0x0069;
const uint16_t REG_PERIODE = 0x006C;
const uint16_t REG_FENETRES = 0x0078;  // 2 octets, puis la phase de départ, 2 octets
const uint16_t REG_HORLOGE = 0x00DE;

}  // namespace

bool DistanceRapide::ecrire(uint16_t registre, const uint8_t* octets, size_t nombre) {
  TwoWire& bus = Steami.wire();
  bus.beginTransmission(VL53L1X_I2C_DEFAULT_ADDR);
  bus.write(static_cast<uint8_t>(registre >> 8));
  bus.write(static_cast<uint8_t>(registre & 0xFF));
  bus.write(octets, nombre);
  return bus.endTransmission() == 0;
}

bool DistanceRapide::relire(uint16_t registre, uint8_t* octets, size_t nombre) {
  TwoWire& bus = Steami.wire();
  bus.beginTransmission(VL53L1X_I2C_DEFAULT_ADDR);
  bus.write(static_cast<uint8_t>(registre >> 8));
  bus.write(static_cast<uint8_t>(registre & 0xFF));
  if (bus.endTransmission(false) != 0 ||
      bus.requestFrom(VL53L1X_I2C_DEFAULT_ADDR, static_cast<uint8_t>(nombre)) != nombre) {
    return false;
  }
  for (size_t i = 0; i < nombre; i++) {
    octets[i] = static_cast<uint8_t>(bus.read());
  }
  return true;
}

bool DistanceRapide::regler() {
  if (!_capteur.begin()) {
    return false;
  }
  // Mode court (moins loin, plus vite) et mesures de 33 ms.
  const uint8_t durees[] = {0x00, 0xD6, 0x07, 0x00, 0x6E, 0x05};
  const uint8_t fenetres[] = {0x07, 0x05, 0x06, 0x06};
  uint8_t horloge[2];
  if (!ecrire(REG_SYSTEM_START, RANGING_STOP) || !ecrire(REG_BOUCLE_TENSION, 0x09) ||
      !ecrire(REG_DEPART_TENSION, 0) || !ecrire(REG_DUREE_PHASE, 0x14) ||
      !ecrire(REG_PHASE_MAX, 0x38) || !ecrire(REG_DUREES, durees, sizeof(durees)) ||
      !ecrire(REG_FENETRES, fenetres, sizeof(fenetres)) ||
      !relire(REG_HORLOGE, horloge, sizeof(horloge))) {
    return false;
  }
  // La période se compte avec l'horloge du capteur, plus 7,5 %.
  const uint32_t battements = ((horloge[0] << 8) | horloge[1]) & 0x3FF;
  const uint32_t periode = battements * PERIODE_MS * 43 / 40;
  const uint8_t octets[] = {static_cast<uint8_t>(periode >> 24),
                            static_cast<uint8_t>(periode >> 16), static_cast<uint8_t>(periode >> 8),
                            static_cast<uint8_t>(periode)};
  return ecrire(REG_PERIODE, octets, sizeof(octets)) &&
         ecrire(REG_SYSTEM_INTERRUPT_CLEAR, INTERRUPT_CLEAR) &&  // oublie l'ancienne mesure
         ecrire(REG_SYSTEM_START, RANGING_START);
}

int DistanceRapide::lire() {
  // SteamiDistance::read() relance le capteur à chaque attente, ce qui couperait la
  // mesure en cours : lire ici, sans relancer.
  const uint32_t debut = millis();
  uint8_t octet;
  if (!relire(REG_GPIO_HV_MUX_CTRL, &octet, 1)) {
    return -1;
  }
  const uint8_t prete = (octet & GPIO_HV_MUX_CTRL_POLARITY) != 0 ? 0 : 1;
  while (true) {
    if (!relire(REG_GPIO_TIO_HV_STATUS, &octet, 1)) {
      return -1;
    }
    if ((octet & GPIO_TIO_HV_STATUS_DATA_READY) == prete) {
      break;
    }
    if (millis() - debut >= ATTENTE_MAX_MS) {
      return -1;
    }
    delay(1);
  }
  uint8_t resultat[RESULT_BLOCK_SIZE];
  if (!relire(REG_RESULT_RANGE_STATUS, resultat, sizeof(resultat)) ||
      !ecrire(REG_SYSTEM_INTERRUPT_CLEAR, INTERRUPT_CLEAR)) {
    return -1;
  }
  if ((resultat[0] & RANGE_STATUS_MASK) != RANGE_STATUS_RAW_VALID) {
    return -1;  // rien en vue, ou mesure douteuse
  }
  const int mm = (resultat[RESULT_DISTANCE_MSB_OFFSET] << 8) | resultat[RESULT_DISTANCE_LSB_OFFSET];
  return mm > 0 ? mm : -1;
}
