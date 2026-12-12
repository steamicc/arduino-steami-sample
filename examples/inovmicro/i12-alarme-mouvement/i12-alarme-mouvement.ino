// Fiche I-Novmicro : fabriquer une alarme de mouvement.
//
// D'après la fiche Fabriquer une alarme de mouvement du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM, CC BY-SA 4.0.
// Jumeau du programme MicroPython i12-alarme-mouvement de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i12-alarme-mouvement
//
// Le bouton MENU arme ou désarme l'alarme, suivi d'une seconde d'attente le temps de retirer la
// main. Une fois armée, l'alarme sonne et écrit la raison sur la console série (115200 bauds) si
// un objet est détecté à moins de DISTANCE_ALERTE (200 mm) ou si la somme des variations
// d'accélération sur les trois axes dépasse SEUIL_MOUVEMENT (0,3 g). La première mesure après
// l'armement sert uniquement de référence et ne déclenche pas l'alarme.
//
// Matériel : le bouton MENU, le capteur de proximité, l'accéléromètre et le haut-parleur de la
// carte, sur toutes les révisions. Aucun montage.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

constexpr uint16_t DISTANCE_ALERTE = 200;
constexpr float SEUIL_MOUVEMENT = 0.3f;
constexpr unsigned int FREQUENCE_ALARME = 2000;
constexpr unsigned long DUREE_ALARME_MS = 500;
constexpr unsigned long DELAI_ARMEMENT_MS = 1000;
constexpr unsigned long PAUSE_MS = 200;

SteamiAccelerometer accelerometre;
SteamiButtons boutons;
SteamiProximity proximite;

bool alarmeArmee = false;
bool premiereMesure = true;
float xAvant = 0.0f;
float yAvant = 0.0f;
float zAvant = 0.0f;

void sonnerAlarme(const char* raison) {
  Serial.println(raison);
  tone(SPEAKER, FREQUENCE_ALARME, DUREE_ALARME_MS);
  delay(DUREE_ALARME_MS);
}

void setup() {
  Serial.begin(115200);
  accelerometre.begin();
  boutons.begin();
  proximite.begin();
  Serial.println("Alarme prête. Appuyer sur MENU pour armer ou désarmer.");
}

void loop() {
  if (boutons.wasPressed(SteamiButton::MENU)) {
    alarmeArmee = !alarmeArmee;
    premiereMesure = true;
    if (alarmeArmee) {
      Serial.println("Alarme ARMÉE");
    } else {
      Serial.println("Alarme DÉSARMÉE");
    }
    delay(DELAI_ARMEMENT_MS);
  }

  SteamiVector mesure = accelerometre.read();
  float variation = 0.0f;
  if (premiereMesure) {
    premiereMesure = false;
  } else {
    variation = fabsf(mesure.x - xAvant) + fabsf(mesure.y - yAvant) + fabsf(mesure.z - zAvant);
  }
  xAvant = mesure.x;
  yAvant = mesure.y;
  zAvant = mesure.z;

  if (alarmeArmee) {
    if (proximite.isNear(DISTANCE_ALERTE)) {
      sonnerAlarme("Présence détectée !");
    } else if (variation > SEUIL_MOUVEMENT) {
      sonnerAlarme("Mouvement détecté !");
    }
  }

  delay(PAUSE_MS);
}
