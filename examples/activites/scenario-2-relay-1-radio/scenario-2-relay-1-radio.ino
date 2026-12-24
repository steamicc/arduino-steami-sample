// Activité « Scénario 2 : premier relais » (STeaMi-R1), version simplifiée : le
// relais écoute les cartes STeaMi et retient la dernière distance reçue de
// STeaMi-S. Il la classe sur trois niveaux : code 0 sous 300 mm (LED rouge),
// 1 sous 600 mm (LED verte), 2 au-delà ou quand le capteur ne voit rien (-1,
// « loin », LED bleue), et annonce ce code d'un octet sous son nom, toutes les
// 150 ms. L'écran montre 4 cartes entendues et le courant de la batterie ; le
// moniteur série (115200 bauds) écrit chaque distance reçue et chaque distance
// relayée. Les autres cartes : scenario-2-peripheral-1 (capteur),
// scenario-2-relay-2 (STeaMi-R2) et scenario-2-peripheral-2 (actionneur), en
// version complète ou simplifiée. Il faut 4 cartes pour essayer le scénario 2.
//
// Attention : le code 0 veut dire « proche » dans ce scénario, et « loin » dans
// le scénario 1 (scenario-1-*). Ne pas faire tourner les deux scénarios à portée
// l'un de l'autre.
//
// Version simplifiée de activites/scenario-2-relay-1, écrite avec SteamiRadio de
// la bibliothèque STeaMi : scenario-2-relay-1 est la version complète, qui montre
// comment ça marche vraiment (STM32duinoBLE, cycle radio et trames écrits dans le
// croquis). Jumelle du programme MicroPython main-vittascience.py de
// activites/scenario-2-relay-1 (micropython-steami-sample). Les trames sont les
// mêmes (distance reçue sur 2 octets, code annoncé sur 1 octet) : ce relais parle
// au capteur et au second relais complets comme aux simplifiés. Il diffère de
// scenario-2-relay-1 :
//   - la radio alterne d'elle-même écoute et annonce, de 0,2 à 0,7 s par cycle, au
//     lieu du cycle 500 ms d'écoute, 550 ms de pause, 500 ms d'annonce, 200 ms de
//     pause ; le moniteur série n'écrit plus les étapes de ce cycle (« Tâche BLE :
//     ... », « Annonce ... ») ;
//   - une distance nouvelle de STeaMi-S met à jour le code annoncé et allume la
//     LED 500 ms ; l'annonce continue avec le dernier code et ne s'arrête que
//     quand STeaMi-S se tait depuis 3 s (au lieu d'une annonce de 500 ms par
//     distance reçue) ;
//   - le capteur est reconnu à son nom exact STeaMi-S (au lieu d'un nom qui
//     commence par STeaMi-S), et une carte entre sur l'écran et dans le moniteur
//     série par son nom (pas STeaMi-R...) au lieu de la longueur de sa donnée
//     (2 octets) ;
//   - une distance s'écrit une fois par tour de boucle et par carte, même si
//     plusieurs trames sont arrivées ;
//   - l'écran montre les 4 cartes au signal le plus fort (au lieu des 4 entendues
//     le plus récemment), et une carte muette depuis 3 s en disparaît ; le courant
//     s'écrit en mA entiers (« I: -12 mA » au lieu de « I: -12.0 mA »).
//
// Matériel : jauge de batterie BQ27441, LED, radio BLE et écran de la carte.

#include <STeaMi.h>
#include <SteamiRadio.h>

const char NOM_CARTE[] = "STeaMi-R1";
const int SEUIL_PROCHE_MM = 300;
const int SEUIL_MOYEN_MM = 600;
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
  bool nouvelleDistance = false;
  int distanceRelayee = 0;
  int pas = ecran.textHeight() + ecran.u(2);
  int y = ecran.u(40);
  char ligne[24];

  ecran.clear();
  ecran.text(NOM_CARTE, SteamiAt::N);
  int montrees = 0;
  int n = radio.devices(cartes, SteamiRadio::MAX_DEVICES, "STeaMi");  // signal le plus fort d'abord
  for (int i = 0; i < n; i++) {
    if (!cartes[i].startsWith("STeaMi-R") && radio.hasValue(cartes[i])) {
      int valeur = radio.value(cartes[i]);
      if (radio.received(cartes[i])) {
        Serial.print("Reçu de ");
        Serial.print(cartes[i]);
        Serial.print(" : ");
        Serial.print(valeur);
        Serial.println(" mm");
        if (cartes[i] == "STeaMi-S") {
          nouvelleDistance = true;
          distanceRelayee = valeur;
        }
      }
      if (montrees < CARTES_AFFICHEES) {
        // Les 4 derniers caractères du nom, puis la distance
        snprintf(ligne, sizeof ligne, "%s: %d", cartes[i].substring(cartes[i].length() - 4).c_str(),
                 valeur);
        ecran.text(ligne, centrerX("XXXX: XXX"), y);
        y += pas;
        montrees++;
      }
    }
  }
  snprintf(ligne, sizeof ligne, "I: %d mA", batterie.current());
  ecran.text(ligne, centrerX("I: XX.X mA"), y + ecran.u(5));
  ecran.show();

  if (nouvelleDistance) {
    Serial.print(NOM_CARTE);
    Serial.print(" annonce la distance : ");
    Serial.print(distanceRelayee);
    Serial.println(" mm");
    // -1 (rien à portée) tombe dans « loin »
    if (distanceRelayee >= 0 && distanceRelayee < SEUIL_PROCHE_MM) {
      radio.advertise(NOM_CARTE, 0, 1);  // 1 octet
      leds.on(SteamiLed::RED);
    } else if (distanceRelayee >= 0 && distanceRelayee < SEUIL_MOYEN_MM) {
      radio.advertise(NOM_CARTE, 1, 1);
      leds.on(SteamiLed::GREEN);
    } else {
      radio.advertise(NOM_CARTE, 2, 1);
      leds.on(SteamiLed::BLUE);
    }
    attendre(500);
    leds.off();
  } else if (!radio.hasValue("STeaMi-S")) {
    radio.stopAdvertising();  // STeaMi-S se tait depuis 3 s
  }
  attendre(200);
}
