// Activité « Scénario 2 : second relais » (STeaMi-R2), version simplifiée : le
// relais écoute le code d'un octet du premier relais STeaMi-R1, allume la LED qui
// lui correspond (0 rouge, 1 verte, sinon bleue) et réannonce ce code sous son
// nom, toutes les 150 ms. Tout code autre que 0 et 1 est réannoncé comme 2.
// L'écran montre le courant de la batterie et 4 cartes entendues (distance, ou
// code reçu d'un relais) ; le moniteur série (115200 bauds) écrit les distances
// et les codes reçus, et chaque code réannoncé. Les autres cartes :
// scenario-2-peripheral-1 (capteur), scenario-2-relay-1 (STeaMi-R1) et
// scenario-2-peripheral-2 (actionneur), en version complète ou simplifiée. Il
// faut 4 cartes pour essayer le scénario 2.
//
// Attention : le code 0 veut dire « proche » dans ce scénario, et « loin » dans
// le scénario 1 (scenario-1-*). Ne pas faire tourner les deux scénarios à portée
// l'un de l'autre.
//
// Version simplifiée de activites/scenario-2-relay-2, écrite avec SteamiRadio de
// la bibliothèque STeaMi : scenario-2-relay-2 est la version complète, qui montre
// comment ça marche vraiment (STM32duinoBLE, cycle radio et trames écrits dans le
// croquis). Jumelle du programme MicroPython main-vittascience.py de
// activites/scenario-2-relay-2 (micropython-steami-sample). Les trames sont les
// mêmes (code reçu et réannoncé sur 1 octet) : ce relais parle au premier relais
// et à l'actionneur complets comme aux simplifiés. Il diffère de
// scenario-2-relay-2 :
//   - la radio alterne d'elle-même écoute et annonce, de 0,2 à 0,7 s par cycle, au
//     lieu du cycle 500 ms d'écoute, 550 ms de pause, 500 ms d'annonce, 200 ms de
//     pause ; le moniteur série n'écrit plus les étapes de ce cycle (« Tâche BLE :
//     ... », « Annonce ... ») ;
//   - un code nouveau de STeaMi-R1 met à jour le code annoncé et allume la LED
//     500 ms ; l'annonce continue avec le dernier code et ne s'arrête que quand
//     STeaMi-R1 se tait depuis 3 s (au lieu d'une annonce de 500 ms par code
//     reçu) ;
//   - le premier relais est reconnu à son nom exact STeaMi-R1 (au lieu de tout nom
//     qui commence par STeaMi-R), et une distance par un nom qui ne commence pas
//     par STeaMi-R, au lieu de la longueur de la donnée (2 octets ou 1 octet) ;
//   - une distance ou un code s'écrit une fois par tour de boucle et par carte,
//     même si plusieurs trames sont arrivées ;
//   - l'écran montre les 4 cartes au signal le plus fort (au lieu des 4 entendues
//     le plus récemment), et une carte muette depuis 3 s en disparaît ; le courant
//     s'écrit en mA entiers (« E:-12 mA » au lieu de « E:-12.00 mA »).
//
// Matériel : jauge de batterie BQ27441, LED, radio BLE et écran de la carte.

#include <STeaMi.h>
#include <SteamiRadio.h>

const char NOM_CARTE[] = "STeaMi-R2";
const char NOM_RELAIS[] = "STeaMi-R1";
const int CARTES_AFFICHEES = 4;

SteamiScreen ecran;
SteamiBattery batterie;
SteamiLed leds;
SteamiRadio radio;

String cartes[SteamiRadio::MAX_DEVICES];

// Attend ms millisecondes sans delay() : la radio n'alterne et n'écoute que dans
// radio.update(), appelé ici en boucle.
void attendre(uint32_t ms) {
  uint32_t debut = millis();
  while (millis() - debut < ms) {
    radio.update();
  }
}

// x qui centre un texte de la longueur du gabarit, jamais hors de l'écran.
int centrerX(const char* gabarit) {
  return max((ecran.width() - ecran.textWidth(gabarit)) / 2, 0);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image de l'écran demande beaucoup de RAM
  batterie.begin();
  Serial.print("Nom de la carte : ");
  Serial.println(NOM_CARTE);
  radio.setInterval(150);
  radio.listen();
}

void loop() {
  bool nouveauCode = false;
  int presence = 0;
  int pas = ecran.textHeight() + ecran.u(2);
  char ligne[24];

  ecran.clear();
  ecran.text(NOM_CARTE, SteamiAt::N);
  snprintf(ligne, sizeof ligne, "E:%d mA", batterie.current());
  ecran.text(ligne, centrerX("E:000.00 mA"), ecran.u(34));
  int y = ecran.u(48);
  int montrees = 0;
  int n = radio.devices(cartes, SteamiRadio::MAX_DEVICES, "STeaMi");  // signal le plus fort d'abord
  for (int i = 0; i < n; i++) {
    if (!radio.hasValue(cartes[i])) {
      continue;
    }
    int valeur = radio.value(cartes[i]);
    if (!cartes[i].startsWith("STeaMi-R")) {
      if (radio.received(cartes[i])) {
        Serial.print("Reçu de ");
        Serial.print(cartes[i]);
        Serial.print(" : ");
        Serial.print(valeur);
        Serial.println(" mm");
      }
    } else if (cartes[i] == NOM_RELAIS) {
      if (radio.received(cartes[i])) {
        Serial.print("Présence reçue de ");
        Serial.print(cartes[i]);
        Serial.print(" : ");
        Serial.println(valeur);
        nouveauCode = true;
        presence = valeur;
      }
    }
    if (montrees < CARTES_AFFICHEES) {
      // Les 4 derniers caractères du nom, puis la distance ou le code
      snprintf(ligne, sizeof ligne, "%s: %d", cartes[i].substring(cartes[i].length() - 4).c_str(),
               valeur);
      ecran.text(ligne, centrerX("XXXX: XXX"), y);
      y += pas;
      montrees++;
    }
  }
  ecran.show();

  if (nouveauCode) {
    Serial.print(NOM_CARTE);
    Serial.print(" annonce la présence : ");
    Serial.println(presence);
    if (presence == 0) {
      radio.advertise(NOM_CARTE, 0, 1);  // 1 octet
      leds.on(SteamiLed::RED);
    } else if (presence == 1) {
      radio.advertise(NOM_CARTE, 1, 1);
      leds.on(SteamiLed::GREEN);
    } else {
      radio.advertise(NOM_CARTE, 2, 1);
      leds.on(SteamiLed::BLUE);
    }
    attendre(500);
    leds.off();
  } else if (!radio.hasValue(NOM_RELAIS)) {
    radio.stopAdvertising();  // STeaMi-R1 se tait depuis 3 s
  }
  attendre(200);
}
