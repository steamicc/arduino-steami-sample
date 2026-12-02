// Décodage des annonces BLE des thermo-hygromètres Xiaomi LYWSD03MMC : voir xiaomi_ble.h.
// Même décodage que le croquis ble/reference-xiaomi, avec en plus la pile (%) et la tension (V).

#include "xiaomi_ble.h"

#include <math.h>
#include <stdio.h>

static const uint16_t UUID_ENV = 0x181A;  // pvvx et atc1441
static const uint16_t UUID_BTHOME = 0xFCD2;
static const uint16_t UUID_MIBEACON = 0xFE95;

static int16_t i16le(const uint8_t* p) { return (int16_t)(p[0] | (p[1] << 8)); }
static uint16_t u16le(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static int16_t i16be(const uint8_t* p) { return (int16_t)((p[0] << 8) | p[1]); }
static uint16_t u16be(const uint8_t* p) { return (uint16_t)((p[0] << 8) | p[1]); }

static void ecrireMac(char mac[18], const uint8_t* octets, bool inverse) {
  for (int i = 0; i < 6; i++) {
    snprintf(mac + 3 * i, 4, i < 5 ? "%02X:" : "%02X", octets[inverse ? 5 - i : i]);
  }
}

// BTHome v2 : taille des données de chaque objet, -1 si l'objet est inconnu.
static int tailleBthome(uint8_t id) {
  if (id >= 0x15 && id <= 0x2F) return 1;  // capteurs binaires, humidité entière, humidité du sol
  switch (id) {
    case 0x00: case 0x01: case 0x09: case 0x0F: case 0x10: case 0x11: case 0x3A: case 0x46:
      return 1;
    case 0x02: case 0x03: case 0x06: case 0x07: case 0x08: case 0x0C: case 0x0D: case 0x0E:
    case 0x12: case 0x13: case 0x14: case 0x3F: case 0x40: case 0x41: case 0x43: case 0x44:
    case 0x45: case 0x47: case 0x48: case 0x49: case 0x4A: case 0x51: case 0x52:
      return 2;
    case 0x04: case 0x05: case 0x0A: case 0x0B: case 0x42: case 0x4B:
      return 3;
    case 0x4C: case 0x4D: case 0x4E: case 0x4F: case 0x50:
      return 4;
    default:
      return -1;
  }
}

static bool lireBthome(const uint8_t* d, int n, MesureXiaomi& m) {
  if (n < 1 || (d[0] & 0x01)) return false;  // vide ou chiffré
  m.format = "bthome";
  m.mac[0] = '\0';
  int i = 1;
  while (i < n) {
    int taille = tailleBthome(d[i]);
    if (taille < 0 || i + 1 + taille > n) break;  // inconnu ou tronqué : on garde ce qui précède
    const uint8_t* v = d + i + 1;
    switch (d[i]) {
      case 0x01: m.batterie = v[0]; break;
      case 0x02: m.temperature = i16le(v) / 100.0f; break;
      case 0x45: m.temperature = i16le(v) / 10.0f; break;
      case 0x03: m.humidite = u16le(v) / 100.0f; break;
      case 0x2E: m.humidite = v[0]; break;
      case 0x0C: m.tension = u16le(v) / 1000.0f; break;
    }
    i += 1 + taille;
  }
  return !isnan(m.temperature) || !isnan(m.humidite);
}

bool decoderXiaomi(const uint8_t* trame, int n, MesureXiaomi& m) {
  int i = 0;
  while (i + 1 < n) {
    int longueur = trame[i];
    if (longueur == 0 || i + 1 + longueur > n) break;
    if (trame[i + 1] == 0x16 && longueur >= 3) {  // données de service
      m.temperature = m.humidite = m.batterie = m.tension = NAN;
      uint16_t uuid = trame[i + 2] | (trame[i + 3] << 8);
      const uint8_t* d = trame + i + 4;
      int dn = longueur - 3;
      if (uuid == UUID_ENV && dn >= 15) {         // pvvx : MAC à l'envers, petit-boutiste
        m.format = "pvvx";
        ecrireMac(m.mac, d, true);
        m.temperature = i16le(d + 6) / 100.0f;
        m.humidite = u16le(d + 8) / 100.0f;
        m.tension = u16le(d + 10) / 1000.0f;
        m.batterie = d[12];
        return true;
      }
      if (uuid == UUID_ENV && dn >= 13) {         // atc1441 : gros-boutiste
        m.format = "atc1441";
        ecrireMac(m.mac, d, false);
        m.temperature = i16be(d + 6) / 10.0f;
        m.humidite = d[8];
        m.batterie = d[9];
        m.tension = u16be(d + 10) / 1000.0f;
        return true;
      }
      if (uuid == UUID_BTHOME && lireBthome(d, dn, m)) return true;
      if (uuid == UUID_MIBEACON) {
        m.format = "mibeacon";
        m.mac[0] = '\0';
        return true;
      }
    }
    i += 1 + longueur;
  }
  return false;
}
