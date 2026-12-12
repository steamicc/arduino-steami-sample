// Fiche I-Novmicro : fabriquer un thérémine (variante avec écran).
//
// D'après la fiche Fabriquer un thérémine du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM,
// CC BY-SA 4.0.
// Jumeau du programme MicroPython i08-theremine-ecran de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i08-theremine-ecran
//
// Même principe que i08-theremine : la distance de la main devant le capteur pilote la hauteur de
// la note jouée sur le buzzer entre 50 mm et 500 mm (du La 4 au La 5), et l'écran affiche la
// distance en millimètres (ou « -- » hors plage) ainsi qu'une barre de progression.
//
// Dessiner sur l'écran prend du temps : millis() limite le rafraîchissement à toutes les 100 ms
// (AFFICHAGE_MS) afin que la note suive la main rapidement. La fonction map() d'Arduino réalise
// la même conversion proportionnelle que map_val() en Python.
//
// Matériel : le capteur de distance, le buzzer et l'écran de la carte, sur toutes les révisions.
// Aucun montage.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

const int DIST_MIN = 50;            // mm : en dessous, silence (trop proche)
const int DIST_MAX = 500;           // mm : au-dessus, silence (trop loin)
const uint32_t FREQ_MIN = 440;      // Hz : La 4
const uint32_t FREQ_MAX = 880;      // Hz : La 5, une octave au-dessus
// Dessiner prend du temps : ne rafraîchir l'écran que toutes les 100 ms pour garder la note vive.
const uint32_t AFFICHAGE_MS = 100;

SteamiScreen ecran;
SteamiDistance capteur;

uint32_t dernierAffichage = 0;

void setup() {
  ecran.begin();
  capteur.begin();
  Serial.begin(115200);
  Serial.println("Thérémine prêt. Bougez la main devant le capteur !");
  dernierAffichage = millis();
}

void loop() {
  int distance = capteur.read();
  bool dansPlage = distance >= DIST_MIN && distance <= DIST_MAX;

  if (dansPlage) {
    // map() d'Arduino est l'équivalent du map_val() écrit en Python.
    uint32_t frequence = map(distance, DIST_MIN, DIST_MAX, FREQ_MIN, FREQ_MAX);
    tone(SPEAKER, frequence);
  } else {
    noTone(SPEAKER);
  }

  uint32_t maintenant = millis();
  if (maintenant - dernierAffichage >= AFFICHAGE_MS) {
    dernierAffichage = maintenant;
    ecran.clear();
    ecran.title("Distance");
    if (dansPlage) {
      int pourcentage = map(distance, DIST_MIN, DIST_MAX, 0, 100);
      ecran.value(distance, "mm");
      ecran.bar(pourcentage);
    } else {
      ecran.value("--", "mm");
      ecran.bar(0);
    }
    ecran.show();
  }

  delay(30);
}
