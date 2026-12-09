// Activité « Scénario 1 : actionneur » (STeaMi-A), version simplifiée : quand le
// relais STeaMi-R annonce une commande d'un octet, l'actionneur allume 200 ms la
// LED verte (commande 1 : présence proche, au plus 300 mm) ou la LED rouge
// (commande 0 : loin, ou rien à portée). Il garde aussi les distances des cartes
// STeaMi qu'il entend directement. L'écran montre 3 cartes entendues et le
// courant de la batterie ; le moniteur série (115200 bauds) écrit les distances
// et les commandes reçues. Les autres cartes : scenario-1-peripheral-1 (capteur)
// et scenario-1-relay (relais), en version complète ou simplifiée. Il faut
// 3 cartes pour essayer le scénario 1.
//
// Version simplifiée de activites/scenario-1-peripheral-2, écrite avec
// SteamiRadio de la bibliothèque STeaMi : scenario-1-peripheral-2 est la version
// complète, qui montre comment ça marche vraiment (STM32duinoBLE, cycle radio et
// lecture des trames écrits dans le croquis). Jumelle du programme MicroPython
// main-vittascience.py de activites/scenario-1-peripheral-2
// (micropython-steami-sample). Les trames sont les mêmes : cet actionneur
// comprend le relais complet comme le simplifié. Il diffère de
// scenario-1-peripheral-2 :
//   - il écoute sans arrêt (au lieu de 500 ms d'écoute, puis 550 ms de pause) et
//     regarde à chaque tour de boucle (300 ms) si une commande nouvelle est
//     arrivée ; le moniteur série n'écrit plus les étapes du scan (« Tâche BLE :
//     ... ») ;
//   - il distingue la commande par le nom (le relais STeaMi-R exactement, au lieu
//     d'un nom qui commence par STeaMi-R) et non plus par la longueur de la donnée
//     (1 octet) ; une carte dont le nom commence par STeaMi-R n'entre ni sur
//     l'écran ni dans le moniteur série des distances ;
//   - le moniteur série écrit la commande reçue comme un nombre (« Présence reçue
//     de STeaMi-R : 1 ») au lieu des octets (« b'\x01' ») ;
//   - une distance s'écrit une fois par tour de boucle et par carte, même si
//     plusieurs trames sont arrivées ;
//   - l'écran montre les 3 cartes au signal le plus fort (au lieu des 3 entendues
//     le plus récemment), et une carte muette depuis 3 s en disparaît ; le courant
//     s'écrit en mA entiers (« I: -12 mA » au lieu de « I: -12.0 mA »).
//
// Matériel : jauge de batterie BQ27441, LED, radio BLE et écran de la carte.

#include <STeaMi.h>
#include <SteamiRadio.h>

const char NOM_CARTE[] = "STeaMi-A";
const char NOM_RELAIS[] = "STeaMi-R";
const int CARTES_AFFICHEES = 3;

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
  int y = ecran.u(36);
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

  if (radio.received(NOM_RELAIS) && radio.hasValue(NOM_RELAIS)) {
    int presence = radio.value(NOM_RELAIS);
    Serial.print("Présence reçue de STeaMi-R : ");
    Serial.println(presence);
    if (presence == 1) {
      leds.on(SteamiLed::GREEN);
      Serial.println("Présence détectée !");
    } else {
      leds.on(SteamiLed::RED);
      Serial.println("Aucune présence détectée.");
    }
    attendre(200);
    leds.off();
  }
  attendre(300);
}
