// Kit cybersécurité : carte sonde de l'écouteur radio.
//
// Jumeau du programme MicroPython ecouteur de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ecouteur
//
// Programme d'observation passive pour l'écouteur radio du wiki du LAB. La carte passe la radio
// en écoute brute de tous les groupes (trames du kit commençant par le marqueur 0x03) et n'émet
// jamais rien.
//
// Sortie série (115200 bauds) :
// - au démarrage : `ECOUTEUR READY <nom_radio>`, ou `ECOUTEUR NO_RADIO` si la pile radio n'a pas
//   démarré ;
// - ensuite, une ligne par trame distincte reçue : `F <HEX> <RSSI>`, avec dédoublonnage sur
//   place des répétitions (fenêtre de 10 s).
//
// Écran : titre « Écouteur », nom radio de la carte et compteur des messages entendus. Le contenu
// des messages n'est jamais affiché sur la carte.
//
// Matériel : une carte STeaMi branchée en USB (V1b ou V1c). Bibliothèque STeaMi 0.77.0 ou plus
// récente (SteamiRadio::sniff et SteamiRadio::receiveFrame).

#include <STeaMi.h>
#include <SteamiRadio.h>
#include <stdio.h>
#include <string.h>

const uint32_t DEDOUBLONNAGE_MS = 10000;
const uint8_t MAX_CACHE = 32;

struct EntreeTrame {
  bool utilisee;
  uint8_t longueur;
  uint8_t octets[steami_radio_msg::FRAME_MAX];
  uint32_t instant;
};

struct EntreeMessage {
  bool utilisee;
  uint8_t cle[3];  // expediteur (2 octets) + numero de message (1 octet)
  uint32_t instant;
};

SteamiScreen ecran;
SteamiRadio radio;
String nomRadio;
uint32_t compteur = 0;
bool pret = false;

EntreeTrame tramesVues[MAX_CACHE];
uint8_t nbTramesVues = 0;
EntreeMessage messagesVus[MAX_CACHE];
uint8_t nbMessagesVus = 0;

void afficher(const String& nom, uint32_t total) {
  char ligne[24];
  snprintf(ligne, sizeof(ligne), "%lu %s", static_cast<unsigned long>(total),
           total <= 1 ? "message" : "messages");
  ecran.clear();
  ecran.title("Écouteur");
  ecran.subtitle(nom.c_str(), ligne);
  ecran.show();
}

void purgerTrames(uint32_t maintenant) {
  uint8_t dst = 0;
  for (uint8_t i = 0; i < nbTramesVues; i++) {
    if (maintenant - tramesVues[i].instant <= DEDOUBLONNAGE_MS) {
      if (dst != i) {
        tramesVues[dst] = tramesVues[i];
      }
      dst++;
    }
  }
  nbTramesVues = dst;
}

bool trameDejaVue(const uint8_t* octets, uint8_t longueur, uint32_t maintenant) {
  purgerTrames(maintenant);
  for (uint8_t i = 0; i < nbTramesVues; i++) {
    if (tramesVues[i].longueur == longueur &&
        memcmp(tramesVues[i].octets, octets, longueur) == 0) {
      return true;
    }
  }
  if (nbTramesVues >= MAX_CACHE) {
    memmove(&tramesVues[0], &tramesVues[1], sizeof(EntreeTrame) * (MAX_CACHE - 1));
    nbTramesVues = MAX_CACHE - 1;
  }
  EntreeTrame& slot = tramesVues[nbTramesVues++];
  slot.utilisee = true;
  slot.longueur = longueur;
  memcpy(slot.octets, octets, longueur);
  slot.instant = maintenant;
  return false;
}

void purgerMessages(uint32_t maintenant) {
  uint8_t dst = 0;
  for (uint8_t i = 0; i < nbMessagesVus; i++) {
    if (maintenant - messagesVus[i].instant <= DEDOUBLONNAGE_MS) {
      if (dst != i) {
        messagesVus[dst] = messagesVus[i];
      }
      dst++;
    }
  }
  nbMessagesVus = dst;
}

bool messageDejaVu(const uint8_t* octets, uint32_t maintenant) {
  purgerMessages(maintenant);
  for (uint8_t i = 0; i < nbMessagesVus; i++) {
    if (memcmp(messagesVus[i].cle, octets + 2, 3) == 0) {
      return true;
    }
  }
  if (nbMessagesVus >= MAX_CACHE) {
    memmove(&messagesVus[0], &messagesVus[1], sizeof(EntreeMessage) * (MAX_CACHE - 1));
    nbMessagesVus = MAX_CACHE - 1;
  }
  EntreeMessage& slot = messagesVus[nbMessagesVus++];
  slot.utilisee = true;
  memcpy(slot.cle, octets + 2, 3);
  slot.instant = maintenant;
  return false;
}

void ecrireTrame(const SteamiRadioFrame& trame) {
  static const char HEX_DIGITS[] = "0123456789ABCDEF";
  char hex[2 * steami_radio_msg::FRAME_MAX + 1];
  for (uint8_t i = 0; i < trame.length; i++) {
    hex[2 * i] = HEX_DIGITS[trame.data[i] >> 4];
    hex[2 * i + 1] = HEX_DIGITS[trame.data[i] & 0x0F];
  }
  hex[2 * trame.length] = '\0';
  Serial.print("F ");
  Serial.print(hex);
  Serial.print(' ');
  Serial.println(static_cast<int>(trame.rssi));
}

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image de l'écran demande beaucoup de mémoire
  if (!radio.begin()) {
    Serial.println("ECOUTEUR NO_RADIO");
    ecran.clear();
    ecran.title("Écouteur");
    ecran.subtitle("Radio absente");
    ecran.show();
    return;
  }
  nomRadio = radio.name();
  radio.sniff(true);
  Serial.print("ECOUTEUR READY ");
  Serial.println(nomRadio);
  afficher(nomRadio, compteur);
  pret = true;
}

void loop() {
  if (!pret) {
    return;
  }
  radio.update();
  SteamiRadioFrame trame;
  while (radio.receiveFrame(trame)) {
    const uint32_t maintenant = millis();
    if (!trameDejaVue(trame.data, trame.length, maintenant)) {
      ecrireTrame(trame);
    }
    if (trame.length >= 5 && !messageDejaVu(trame.data, maintenant)) {
      compteur++;
      afficher(nomRadio, compteur);
    }
  }
  delay(10);
}
