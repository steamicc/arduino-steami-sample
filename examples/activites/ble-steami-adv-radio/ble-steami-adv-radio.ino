// Réseau de cartes qui partagent leur distance, version simplifiée : chaque
// carte mesure une distance avec son capteur VL53L1X, l'annonce en BLE sous le
// nom STeaMi-XXXX, écoute les autres cartes STeaMi et affiche sa distance et
// celles de 4 cartes entendues. Le moniteur série (115200 bauds) écrit chaque
// distance reçue, en mm.
//
// Version simplifiée de activites/ble-steami-adv, écrite avec SteamiRadio de la
// bibliothèque STeaMi : ble-steami-adv est la version complète, qui montre
// comment ça marche vraiment (STM32duinoBLE, cycle radio et trame écrits dans le
// croquis). Jumelle du programme MicroPython main-vittascience.py de
// activites/ble-steami-adv (micropython-steami-sample). La trame est la même (nom
// complet 0x09, puis la distance en mm sur 2 octets, int16 petit-boutiste, sans
// identifiant de fabricant) : une carte avec ce croquis et une carte avec
// ble-steami-adv, ou avec un programme MicroPython, se voient. Elle diffère de
// ble-steami-adv :
//   - la radio alterne d'elle-même annonce (toutes les 150 ms) et écoute, de
//     0,2 à 0,7 s par cycle, au lieu du cycle 200 à 711 ms d'écoute, au hasard,
//     250 ms de pause, 200 ms d'annonce, 200 ms de pause ; le moniteur série
//     n'écrit plus les étapes de ce cycle (« Tâche BLE : ... ») ;
//   - une seule boucle, toutes les 200 ms, lit le capteur, met à jour l'annonce,
//     écrit les distances reçues depuis le tour précédent (une ligne par carte,
//     même si plusieurs trames sont arrivées) et redessine l'écran (au lieu du
//     capteur lu chaque seconde) ;
//   - l'écran montre les 4 cartes au signal le plus fort (au lieu des 4 entendues
//     le plus récemment), et une carte muette depuis 3 s en disparaît ;
//   - le nom STeaMi-XXXX vient de l'identifiant unique de la puce : il reste le
//     même d'un démarrage à l'autre, et c'est celui du programme MicroPython sur
//     la même carte (au lieu de la fin de l'adresse Bluetooth, tirée au hasard à
//     chaque démarrage).
//
// Matériel : capteur de distance VL53L1X, radio BLE et écran de la carte. Il faut
// au moins 2 cartes pour voir un échange.

#include <STeaMi.h>
#include <SteamiRadio.h>

const int CARTES_AFFICHEES = 4;

SteamiScreen ecran;
SteamiDistance capteur;
SteamiRadio radio;

String nomCarte;
String cartes[SteamiRadio::MAX_DEVICES];

// x qui centre un texte de la longueur du gabarit.
int centrerX(const char* gabarit) {
  return (ecran.width() - ecran.textWidth(gabarit)) / 2;
}

// Attend ms millisecondes sans delay() : la radio n'alterne et n'écoute que dans
// radio.update(), appelé ici en boucle.
void attendre(uint32_t ms) {
  uint32_t debut = millis();
  while (millis() - debut < ms) {
    radio.update();
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image de l'écran demande beaucoup de RAM
  capteur.begin();
  nomCarte = radio.name();
  Serial.print("Nom de la carte : ");
  Serial.println(nomCarte);
  radio.setInterval(150);
  radio.listen();
}

void loop() {
  int distanceLocale = capteur.read();  // en mm ; -1 sans mesure
  radio.advertise(nomCarte, distanceLocale);
  int n = radio.devices(cartes, SteamiRadio::MAX_DEVICES, "STeaMi");  // signal le plus fort d'abord
  for (int i = 0; i < n; i++) {
    if (radio.received(cartes[i]) && radio.hasValue(cartes[i])) {
      Serial.print("Reçu de ");
      Serial.print(cartes[i]);
      Serial.print(" : ");
      Serial.print(radio.value(cartes[i]));
      Serial.println(" mm");
    }
  }

  int hauteurLigne = ecran.textHeight() + ecran.u(2);
  char ligne[24];
  ecran.clear();
  ecran.text(nomCarte.c_str(), SteamiAt::N);
  snprintf(ligne, sizeof ligne, "Moi : %d", distanceLocale);
  ecran.text(ligne, centrerX("Moi : XXX"), ecran.u(34));
  int y = ecran.u(50);
  int montrees = 0;
  for (int i = 0; i < n && montrees < CARTES_AFFICHEES; i++) {
    if (radio.hasValue(cartes[i])) {
      // Les 4 derniers caractères du nom, puis la distance
      snprintf(ligne, sizeof ligne, "%s: %d", cartes[i].substring(cartes[i].length() - 4).c_str(),
               radio.value(cartes[i]));
      ecran.text(ligne, centrerX("XXXX: XXX"), y);
      y += hauteurLigne;
      montrees++;
    }
  }
  ecran.show();
  attendre(200);
}
