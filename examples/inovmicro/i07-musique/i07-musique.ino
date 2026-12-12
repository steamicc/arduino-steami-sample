// Fiche I-Novmicro : composer une mélodie (Tetris).
//
// D'après la fiche Composer une mélodie du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM,
// CC BY-SA 4.0.
// Jumeau du programme MicroPython i07-musique de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i07-musique
//
// Joue en boucle sur le buzzer le thème principal de Tetris (« Korobeïniki », air traditionnel
// russe de 1861, popularisé par le jeu Nintendo en 1989), transposé une octave en dessous pour
// mieux sonner sur le buzzer.
//
// tone(SPEAKER, frequence, dureeMs) lance la note et rend la main : la note s'arrête seule, d'où
// le delay() qui attend la fin de sa durée. Un petit silence de 30 ms sépare deux notes.
//
// Matériel : le buzzer de la carte, sur toutes les révisions. Aucun montage.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

// Fréquences des notes en hertz (Hz). Le chiffre indique l'octave.
const uint32_t LA_3 = 220;
const uint32_t SI_3 = 247;
const uint32_t DO_4 = 262;
const uint32_t RE_4 = 294;
const uint32_t MI_4 = 330;
const uint32_t FA_4 = 349;
const uint32_t SOL_4 = 392;
const uint32_t LA_4 = 440;

// Durées en millisecondes (ms).
const uint32_t CROCHE = 250;
const uint32_t NOIRE = 500;

struct Note {
  uint32_t frequence;
  uint32_t dureeMs;
};

const Note PARTITION[] = {
  {MI_4, NOIRE},
  {SI_3, CROCHE},
  {DO_4, CROCHE},
  {RE_4, NOIRE},
  {DO_4, CROCHE},
  {SI_3, CROCHE},
  {LA_3, NOIRE},
  {LA_3, CROCHE},
  {DO_4, CROCHE},
  {MI_4, NOIRE},
  {RE_4, CROCHE},
  {DO_4, CROCHE},
  {SI_3, NOIRE},
  {SI_3, CROCHE},
  {DO_4, CROCHE},
  {RE_4, NOIRE},
  {MI_4, NOIRE},
  {DO_4, NOIRE},
  {LA_3, NOIRE},
  {LA_3, NOIRE},
  {RE_4, NOIRE},
  {FA_4, CROCHE},
  {LA_4, CROCHE},
  {LA_4, CROCHE},
  {SOL_4, CROCHE},
  {FA_4, CROCHE},
  {MI_4, NOIRE},
  {DO_4, NOIRE},
  {MI_4, NOIRE},
  {RE_4, CROCHE},
  {DO_4, CROCHE},
  {SI_3, NOIRE},
  {SI_3, CROCHE},
};

// Joue une note à la fréquence demandée pendant dureeMs.
void jouerNote(uint32_t frequence, uint32_t dureeMs) {
  tone(SPEAKER, frequence, dureeMs);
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
