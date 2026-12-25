// Ventilation automatique Jacdac : le relais met en marche un petit ventilateur
// quand la température dépasse la consigne, et l'arrête quand elle est
// redescendue d'un demi-degré. Cet écart évite que le relais claque sans arrêt
// autour de la consigne. Au départ, la consigne est 2 degrés au-dessus de la
// température mesurée ; le bouton A la baisse d'un demi-degré, le bouton B la
// monte.
//
// Pour essayer sans attendre : baisser la consigne avec A, ou réchauffer le
// module Env Sensor dans la main.
//
// Si le capteur est débranché, le croquis arrête le ventilateur. Si le module
// Relay redémarre, son contact s'ouvre : le croquis le referme au tour suivant.
//
// Matériel : les modules Env Sensor, Relay et Power du kit Jacdac B de
// KittenBot, branchés sur le connecteur Jacdac de la carte, l'écran, les
// boutons A et B, et un ventilateur de 5 V avec sa pile ou son alimentation,
// dont un fil passe par le contact du relais. Sans ventilateur, écouter le clic
// du relais. Le relais demande plus de courant que le connecteur de la carte
// n'en donne : brancher aussi le module Power, avec son chargeur (sans lui, une
// ligne J05 s'affiche). Le contact du relais accepte 5 V et 1 A au plus : ne
// jamais y brancher le secteur.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
SteamiButtons boutons;
JacdacEnvSensor capteur;
JacdacRelay relais;

const float ECART = 0.5;  // degrés entre la mise en marche et l'arrêt
const float PAS = 0.5;    // degrés par appui sur A ou B

float consigne = NAN;  // fixée à la première mesure
bool marche = false;   // le ventilateur doit tourner
String affiche;        // ce que montre l'écran

// Vrai si le ventilateur doit tourner
bool decider(float temperature) {
  if (isnan(temperature) || isnan(consigne)) {  // le capteur est débranché
    return false;
  }
  return temperature > (marche ? consigne - ECART : consigne);
}

void afficher(float temperature) {
  String texte = isnan(consigne) ? String("Capteur absent") : "Consigne " + String(consigne, 1);
  String nouveau = String(temperature, 1) + texte + marche;
  if (nouveau == affiche) {
    return;
  }
  affiche = nouveau;
  ecran.clear();
  ecran.title("VENTILATION");
  ecran.value(temperature, "°C", marche ? STEAMI_GREEN : STEAMI_WHITE);
  ecran.subtitle(texte.c_str(), marche ? "En marche" : "Arrêt", STEAMI_LIGHT);
  ecran.show();
}

void setup() {
  Serial.begin(115200);  // un module absent y est signalé (J01)
  ecran.begin();
  boutons.begin();
}

void loop() {
  float temperature = capteur.temperature();
  if (isnan(consigne) && !isnan(temperature)) {
    consigne = roundf(temperature) + 2;
  }
  int appuis = boutons.getPresses(SteamiButton::B) - boutons.getPresses(SteamiButton::A);
  consigne += PAS * appuis;  // reste NAN sans première mesure
  marche = decider(temperature);
  if (marche != relais.isOn()) {
    if (marche) {
      relais.on();
    } else {
      relais.off();
    }
  }
  afficher(temperature);
  delay(200);
}
