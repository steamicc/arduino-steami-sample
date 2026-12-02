// Format des messages partagé par les périphériques et les relais du
// scénario 3, porté du module MicroPython scenario/scenario_3/mesh.py :
// https://github.com/steamicc/micropython-steami-sample/blob/main/scenario/scenario_3/mesh.py
// Ce fichier est le même dans les six croquis scenario-3-… : le modifier
// partout à la fois.
//
// Une annonce BLE classique tient en 31 octets au plus, donc le message est
// rangé en binaire plutôt qu'en JSON :
//
//     Flags                       3 octets
//     Nom complet                11 octets  (« STeaMi-P1 »)
//     Données du fabricant       10 octets  (longueur, type, identifiant, message)
//                                ---------
//                                24 octets
//
// Le message lui-même fait 6 octets, masqués par un XOR avec KEY :
//
//     src   uint8  rang de l'émetteur dans NODES
//     dst   uint8  rang du destinataire dans NODES
//     seq   uint8  numéro de séquence de l'émetteur, de 0 à 255 puis 0
//     hop   uint8  nombre de relais déjà traversés
//     value int16  la distance en mm, petit-boutiste

#pragma once

#include <Arduino.h>

const char* const NODES[] = {
  "STeaMi-P1",
  "STeaMi-P2",
  "STeaMi-P3",
  "STeaMi-R1",
  "STeaMi-R2",
  "STeaMi-R3",
};
const int NODE_COUNT = sizeof NODES / sizeof NODES[0];

const uint8_t KEY = 0x5A;            // clé XOR commune : cache les données, sans vrai chiffrement
const uint16_t COMPANY_ID = 0xFFFF;  // réservé par le Bluetooth SIG aux essais et aux prototypes
const uint8_t MAX_HOPS = 3;          // un relais jette un message déjà passé par 3 relais
const int MESSAGE_LEN = 6;

struct MeshMessage {
  uint8_t src;                       // rangs dans NODES
  uint8_t dst;
  uint8_t seq;
  uint8_t hop;
  int16_t value;
};

// Rang de name dans NODES, -1 s'il n'y est pas.
inline int nodeIndex(const char* name) {
  for (int i = 0; i < NODE_COUNT; i++) {
    if (strcmp(NODES[i], name) == 0) return i;
  }
  return -1;
}

// La trame d'un message annoncé par le nœud name (31 octets au plus dans out) ;
// renvoie sa longueur. src reste le nœud qui a créé le message : un relais
// le retransmet sous son propre nom, mais garde src, pour que les autres
// reconnaissent un doublon.
inline int meshEncode(uint8_t* out, const char* name, const MeshMessage& m) {
  uint8_t message[MESSAGE_LEN] = {
    m.src, m.dst, m.seq, m.hop,
    (uint8_t)(m.value & 0xFF), (uint8_t)((m.value >> 8) & 0xFF),
  };
  int nameLen = strlen(name);
  int i = 0;
  out[i++] = 2;                      // Flags : LE General Discoverable, sans BR/EDR
  out[i++] = 0x01;
  out[i++] = 0x06;
  out[i++] = nameLen + 1;            // nom complet
  out[i++] = 0x09;
  memcpy(out + i, name, nameLen);
  i += nameLen;
  out[i++] = 2 + MESSAGE_LEN + 1;    // données du fabricant
  out[i++] = 0xFF;
  out[i++] = COMPANY_ID & 0xFF;
  out[i++] = COMPANY_ID >> 8;
  for (int k = 0; k < MESSAGE_LEN; k++) {
    out[i++] = message[k] ^ KEY;
  }
  return i;
}

// Lit le message d'une trame ; faux si elle n'en porte pas.
inline bool meshDecode(const uint8_t* adv, int n, MeshMessage& m) {
  int i = 0;
  while (i + 1 < n) {
    int length = adv[i];
    if (length == 0) break;
    if (adv[i + 1] == 0xFF) {
      int manLen = min(i + 1 + length, n) - (i + 2);
      const uint8_t* man = adv + i + 2;
      if (manLen != 2 + MESSAGE_LEN || (man[0] | (man[1] << 8)) != COMPANY_ID) return false;
      uint8_t message[MESSAGE_LEN];
      for (int k = 0; k < MESSAGE_LEN; k++) {
        message[k] = man[2 + k] ^ KEY;
      }
      if (message[0] >= NODE_COUNT || message[1] >= NODE_COUNT) return false;
      m.src = message[0];
      m.dst = message[1];
      m.seq = message[2];
      m.hop = message[3];
      m.value = (int16_t)(message[4] | (message[5] << 8));
      return true;
    }
    i += 1 + length;
  }
  return false;
}

// Vrai si seq est plus récent que le dernier numéro vu de src (et le retient).
// lastSeq[src] vaut -1 tant que rien n'est venu de src. Les numéros
// repartent de 0 après 255 : un numéro jusqu'à 127 pas en avant est plus récent.
inline bool isNew(int lastSeq[NODE_COUNT], uint8_t src, uint8_t seq) {
  int last = lastSeq[src];
  if (last >= 0) {
    int ahead = (seq - last + 256) % 256;
    if (!(0 < ahead && ahead < 128)) return false;
  }
  lastSeq[src] = seq;
  return true;
}
