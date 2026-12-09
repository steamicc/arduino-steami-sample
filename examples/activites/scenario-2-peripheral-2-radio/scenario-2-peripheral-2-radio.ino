// Activité « Scénario 2 : actionneur » (STeaMi-A), version simplifiée :
// l'actionneur écoute le code d'un octet de STeaMi-R2 et allume 200 ms la LED
// rouge (0 : sous 300 mm), verte (1 : de 300 à 600 mm) ou bleue (2 : au-delà de
// 600 mm, ou rien à portée). Il garde aussi les distances des cartes STeaMi qu'il
// entend directement. Il n'écoute que R2 : le code passe donc par les deux
// relais. L'écran montre 4 cartes entendues et le courant de la batterie ; le
// moniteur série (115200 bauds) écrit les distances reçues et chaque présence.
// Les autres cartes : scenario-2-peripheral-1 (capteur), scenario-2-relay-1
// (STeaMi-R1) et scenario-2-relay-2 (STeaMi-R2), en version complète ou
// simplifiée. Il faut 4 cartes pour essayer le scénario 2.
//
// Attention : le code 0 veut dire « proche » dans ce scénario, et « loin » dans
// le scénario 1 (scenario-1-*). Ne pas faire tourner les deux scénarios à portée
// l'un de l'autre.
//
// Version simplifiée de activites/scenario-2-peripheral-2, écrite avec
// SteamiRadio de la bibliothèque STeaMi : scenario-2-peripheral-2 est la version
// complète, qui montre comment ça marche vraiment (STM32duinoBLE, cycle radio et
// lecture des trames écrits dans le croquis). Jumelle du programme MicroPython
// main-vittascience.py de activites/scenario-2-peripheral-2
// (micropython-steami-sample). Les trames sont les mêmes : cet actionneur
// comprend le second relais complet comme le simplifié. Il diffère de
// scenario-2-peripheral-2 :
//   - il écoute sans arrêt (au lieu de 500 ms d'écoute, puis 550 ms de pause) et
//     regarde à chaque tour de boucle (300 ms) si un code nouveau est arrivé ; le
//     moniteur série n'écrit plus les étapes du scan (« Tâche BLE : ... ») ;
//   - il reconnaît le code par le nom (STeaMi-R2 exactement, au lieu d'un nom qui
//     commence par STeaMi-R2) et non plus par la longueur de la donnée (1 octet) ;
//     une distance vient d'une carte dont le nom ne commence pas par STeaMi-R ;
//   - une distance s'écrit une fois par tour de boucle et par carte, même si
//     plusieurs trames sont arrivées ;
//   - l'écran montre les 4 cartes au signal le plus fort (au lieu des 4 entendues
//     le plus récemment), et une carte muette depuis 3 s en disparaît ; le courant
//     s'écrit en mA entiers (« I: -12 mA » au lieu de « I: -12.0 mA »).
//
// Matériel : jauge de batterie BQ27441, LED, radio BLE et écran de la carte.

#include <STeaMi.h>
#include <SteamiRadio.h>

const char NOM_CARTE[] = "STeaMi-A";
const char NOM_RELAIS[] = "STeaMi-R2";
const int CARTES_AFFICHEES = 4;

SteamiScreen ecran;
SteamiBattery batterie;
SteamiLed leds;
SteamiRadio radio;

String cartes[SteamiRadio::MAX_DEVICES];

// Attend ms millisecondes sans delay() : la radio n'écoute que dans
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
  radio.listen();
}

void loop() {
  int pas = ecran.textHeight() + ecran.u(2);
  int y = ecran.u(40);
  char ligne[24];

  ecran.clear();
  ecran.text(NOM_CARTE, SteamiAt::N);
  int montrees = 0;
  int n = radio.devices(cartes, SteamiRadio::MAX_DEVICES, "STeaMi");  // signal le plus fort d'abord
  for (int i = 0; i < n; i++) {
    bool distance = !cartes[i].startsWith("STeaMi-R");
    if (!radio.hasValue(cartes[i]) || !(distance || cartes[i] == NOM_RELAIS)) {
      continue;
    }
    int valeur = radio.value(cartes[i]);
    if (distance && radio.received(cartes[i])) {
      Serial.print("Reçu de ");
      Serial.print(cartes[i]);
      Serial.print(" : ");
      Serial.print(valeur);
      Serial.println(" mm");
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
  snprintf(ligne, sizeof ligne, "I: %d mA", batterie.current());
  ecran.text(ligne, centrerX("I: XX.X mA"), y + ecran.u(5));
  ecran.show();

  if (radio.received(NOM_RELAIS) && radio.hasValue(NOM_RELAIS)) {
    int presence = radio.value(NOM_RELAIS);
    if (presence == 0) {
      leds.on(SteamiLed::RED);
      Serial.println("Présence détectée à moins de 300 mm !");
    } else if (presence == 1) {
      leds.on(SteamiLed::GREEN);
      Serial.println("Présence détectée entre 300 mm et 600 mm !");
    } else if (presence == 2) {
      leds.on(SteamiLed::BLUE);
      Serial.println("Présence détectée au-delà de 600 mm !");
    }
    attendre(200);
    leds.off();
  }
  attendre(300);
}
