// Fiche I-Novmicro : envoyer des messages en code Morse.
//
// D'après la fiche Envoyer des messages en code Morse du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM, CC BY-SA 4.0.
// Jumeau du programme MicroPython i06-code-morse de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i06-code-morse
//
// Un émetteur Morse : chaque appui sur le bouton A joue un point (un La, 440 Hz, pendant 100 ms),
// chaque appui sur B un trait (300 ms). La console série (115200 bauds) écrit « . » ou « - » à
// chaque signal. Pour envoyer SOS : A A A, pause, B B B, pause, A A A.
//
// tone(SPEAKER, frequence, duree_ms) lance la note et rend la main : la note s'arrête seule, d'où
// le delay() qui attend la fin de sa durée. Le croquis teste « a été appuyé » (wasPressed) : un
// appui pendant un signal est retenu et joué après.
//
// Un croquis n'a pas de commande d'arrêt : il tourne tant que la carte est alimentée, et jusqu'à ce
// qu'un autre programme le remplace.
//
// Matériel : le buzzer et les boutons A et B de la carte, sur toutes les révisions. Aucun montage.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

const uint32_t FREQUENCE = 440;    // un La, en hertz
const uint32_t DUREE_POINT = 100;  // en millisecondes (codage Morse standard)
const uint32_t DUREE_TIRET = 300;

SteamiButtons boutons;

// Joue un La pendant la durée demandée.
void beep(uint32_t dureeMs) {
  tone(SPEAKER, FREQUENCE, dureeMs);
  delay(dureeMs);
}

void setup() {
  Serial.begin(115200);
  boutons.begin();
  Serial.println("Émetteur Morse prêt. A = point, B = tiret.");
}

void loop() {
  if (boutons.wasPressed(SteamiButton::A)) {
    Serial.print('.');
    beep(DUREE_POINT);
  }
  if (boutons.wasPressed(SteamiButton::B)) {
    Serial.print('-');
    beep(DUREE_TIRET);
  }
  delay(20);
}
