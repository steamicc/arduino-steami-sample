// Fiche I-Novmicro : composer une mélodie (Super Mario Bros).
//
// D'après la fiche Composer une mélodie du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM,
// CC BY-SA 4.0.
// Jumeau du programme MicroPython i07-musique-mario de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i07-musique-mario
//
// Joue en boucle sur le buzzer l'ouverture du Ground Theme de Super Mario Bros (Koji Kondo,
// 1985).
//
// tone(SPEAKER, frequence, dureeMs) lance la note et rend la main : la note s'arrête seule, d'où
// le delay() qui attend la fin de sa durée. Une fréquence de 0 coupe le buzzer avec noTone().
// Un petit silence de 30 ms sépare deux notes.
//
// Matériel : le buzzer de la carte, sur toutes les révisions. Aucun montage.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

// Fréquences des notes en hertz (Hz). 0 Hz est traité comme un silence.
const uint32_t SILENCE = 0;
const uint32_t SOL_4 = 392;
const uint32_t DO_5 = 523;
const uint32_t MI_5 = 659;
const uint32_t SOL_5 = 784;

// Durées en millisecondes (ms). Avec les 30 ms de silence entre deux notes, une croche prend
// 150 ms et une noire 300 ms : le tempo du jeu, 200 noires par minute.
const uint32_t CROCHE = 120;
const uint32_t NOIRE = 270;

struct Note {
  uint32_t frequence;
  uint32_t dureeMs;
};

const Note PARTITION[] = {
  {MI_5, CROCHE},    {MI_5, CROCHE},    {SILENCE, CROCHE}, {MI_5, CROCHE},
  {SILENCE, CROCHE}, {DO_5, CROCHE},    {MI_5, CROCHE},    {SILENCE, CROCHE},
  {SOL_5, NOIRE},    {SILENCE, NOIRE},
  {SOL_4, NOIRE},    {SILENCE, NOIRE},
};

// Joue une note à la fréquence demandée pendant dureeMs (0 Hz = silence).
void jouerNote(uint32_t frequence, uint32_t dureeMs) {
  if (frequence == 0) {
    noTone(SPEAKER);
  } else {
    tone(SPEAKER, frequence, dureeMs);
  }
  delay(dureeMs);
}

void setup() {
  // Rien à initialiser : le buzzer est prêt dès le démarrage.
}

void loop() {
  for (const Note& note : PARTITION) {
    jouerNote(note.frequence, note.dureeMs);
    delay(30);  // petit silence entre deux notes
  }
}
