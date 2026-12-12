// Fiche I-Novmicro : fabriquer un thérémine.
//
// D'après la fiche Fabriquer un thérémine du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM,
// CC BY-SA 4.0.
// Jumeau du programme MicroPython i08-theremine de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i08-theremine
//
// Un thérémine : approcher ou éloigner la main devant le capteur de distance fait varier la note
// jouée par le buzzer, du La 4 (440 Hz) au La 5 (880 Hz), pour une distance comprise entre 50 mm
// et 500 mm. Hors de cette plage ou sans cible détectée (-1), le buzzer se tait.
//
// tone(SPEAKER, frequence) sans durée maintient la note jusqu'au prochain appel ou à noTone().
// La fonction map() d'Arduino réalise la même conversion proportionnelle que map_val() en Python.
//
// Matériel : le capteur de distance et le buzzer de la carte, sur toutes les révisions.
// Aucun montage.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

const int DIST_MIN = 50;        // mm : en dessous, silence (trop proche)
const int DIST_MAX = 500;       // mm : au-dessus, silence (trop loin)
const uint32_t FREQ_MIN = 440;  // Hz : La 4
const uint32_t FREQ_MAX = 880;  // Hz : La 5, une octave au-dessus

SteamiDistance capteur;

void setup() {
  Serial.begin(115200);
  capteur.begin();
  Serial.println("Thérémine prêt. Bougez la main devant le capteur !");
}

void loop() {
  int distance = capteur.read();
  if (distance >= DIST_MIN && distance <= DIST_MAX) {
    // map() d'Arduino est l'équivalent du map_val() écrit en Python.
    uint32_t frequence = map(distance, DIST_MIN, DIST_MAX, FREQ_MIN, FREQ_MAX);
    tone(SPEAKER, frequence);
  } else {
    noTone(SPEAKER);
  }
  delay(30);
}
