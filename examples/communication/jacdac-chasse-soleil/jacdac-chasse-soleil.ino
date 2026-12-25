// Chasse au soleil Jacdac : où orienter un panneau solaire ? Tourner lentement
// le module dans toutes les directions : l'écran montre la lumière reçue et
// garde le record. Quand on repasse par la meilleure direction, la jauge devient
// verte. Le bouton A efface le record, pour recommencer à une autre heure ou
// dans une autre pièce.
//
// Matériel : le module Solar Sensor du Climate Action Kit de Forward Education,
// branché sur le connecteur Jacdac de la carte, l'écran et le bouton A. Ne
// jamais regarder le soleil en face : c'est l'écran qu'il faut regarder. Sans le
// module, l'écran affiche --.
#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
SteamiButtons boutons;
JacdacSolarSensor capteur;

const float MARGE = 3;  // à moins de 3 points du record, la direction est bonne

float record = 0;

bool bonneDirection(float lumiere) {
  return record > 0 && lumiere >= record - MARGE;
}

void afficher(float lumiere) {
  SteamiRgb couleur = bonneDirection(lumiere) ? STEAMI_GREEN : STEAMI_YELLOW;
  String texte = "Record " + String((int)lrintf(record)) + " %";
  ecran.clear();
  ecran.gauge(lumiere, 0, 100, couleur);
  ecran.title("SOLEIL");
  ecran.value(roundf(lumiere), "%", couleur);
  ecran.subtitle(texte.c_str(), STEAMI_LIGHT);
  ecran.show();
}

void setup() {
  Serial.begin(115200);  // un module absent y est signalé (J01)
  ecran.begin();
  boutons.begin();
}

void loop() {
  if (boutons.wasPressed(SteamiButton::A)) {
    record = 0;
  }
  float lumiere = capteur.lightLevel();
  if (lumiere > record) {  // jamais vrai avec NAN, quand le module est débranché
    record = lumiere;
  }
  afficher(lumiere);
  delay(50);
}
