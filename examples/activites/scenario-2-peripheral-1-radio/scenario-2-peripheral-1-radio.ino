// Activité « Scénario 2 : capteur » (STeaMi-S), version simplifiée : la carte
// STeaMi-S mesure la distance chaque seconde et l'annonce en BLE sans connexion
// possible : son nom, puis la distance en mm dans les données fabricant (int16
// petit-boutiste, sans identifiant de fabricant), toutes les 150 ms. L'écran
// montre le nom, la distance (-1 quand le capteur ne voit rien) et le courant de
// la batterie. Les autres cartes : scenario-2-relay-1, scenario-2-relay-2 et
// scenario-2-peripheral-2, en version complète ou simplifiée. Il faut 4 cartes
// pour essayer le scénario 2.
//
// Version simplifiée de activites/scenario-2-peripheral-1, écrite avec
// SteamiRadio de la bibliothèque STeaMi : scenario-2-peripheral-1 est la version
// complète, qui montre comment ça marche vraiment (STM32duinoBLE, trame écrite
// octet par octet). Jumelle du programme MicroPython main-vittascience.py de
// activites/scenario-2-peripheral-1 (micropython-steami-sample). La trame est la
// même : cette carte parle au premier relais complet comme au simplifié, et aux
// programmes MicroPython. Elle diffère de scenario-2-peripheral-1 :
//   - l'annonce est continue, sans la pause de 200 ms après chaque seconde
//     d'annonce ; le moniteur série n'écrit plus les étapes de l'annonce
//     (« Tâche BLE : ... », « Annonce ... ») ;
//   - une seule boucle lit le capteur et la batterie, met à jour l'annonce et
//     l'écran chaque seconde (au lieu de l'écran redessiné toutes les 300 ms) ;
//   - le courant s'écrit en mA entiers (« I: -12 mA » au lieu de « I: -12.0 mA »).
//
// Matériel : capteur de distance VL53L1X, jauge de batterie BQ27441, radio BLE et
// écran de la carte.

#include <STeaMi.h>
#include <SteamiRadio.h>

const char NOM_CARTE[] = "STeaMi-S";

SteamiScreen ecran;
SteamiBattery batterie;
SteamiDistance capteur;
SteamiRadio radio;

// Attend ms millisecondes sans delay() : la radio n'annonce que dans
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
  capteur.begin();
  Serial.print("Nom de la carte : ");
  Serial.println(NOM_CARTE);
  radio.setInterval(150);
}

void loop() {
  int y = ecran.u(50);
  int pas = ecran.textHeight() + ecran.u(2);
  int distanceLocale = capteur.read();  // en mm ; -1 sans mesure
  int courant = batterie.current();     // en mA
  radio.advertise(NOM_CARTE, distanceLocale);
  char ligne[24];
  ecran.clear();
  ecran.text(NOM_CARTE, centrerX(NOM_CARTE), y);
  snprintf(ligne, sizeof ligne, "Moi : %d", distanceLocale);
  ecran.text(ligne, centrerX("Moi : XXX"), y + pas);
  snprintf(ligne, sizeof ligne, "I: %d mA", courant);
  ecran.text(ligne, centrerX("I: XX.X mA"), y + 2 * pas);
  ecran.show();
  attendre(1000);
}
