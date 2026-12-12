// Fiche I-Novmicro : composer une mélodie (Kirby's Dream Land).
//
// D'après la fiche Composer une mélodie du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM,
// CC BY-SA 4.0.
// Jumeau du programme MicroPython i07-musique-kirby de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i07-musique-kirby
//
// Joue en boucle sur le buzzer le thème Green Greens de Kirby's Dream Land (Jun Ishikawa, 1992).
//
// tone(SPEAKER, frequence, dureeMs) lance la note et rend la main : la note s'arrête seule, d'où
// le delay() qui attend la fin de sa durée. Un petit silence de 30 ms sépare deux notes.
//
// Matériel : le buzzer de la carte, sur toutes les révisions. Aucun montage.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

// Fréquences des notes en hertz (Hz).
const uint32_t DO_5 = 523;
const uint32_t RE_5 = 587;
const uint32_t MI_5 = 659;
const uint32_t FA_5 = 698;
const uint32_t SOL_5 = 784;
const uint32_t LA_5 = 880;
const uint32_t SI_5 = 988;

// Durées en millisecondes (ms).
const uint32_t CROCHE = 250;
const uint32_t NOIRE = 500;

struct Note {
  uint32_t frequence;
  uint32_t dureeMs;
};

const Note PARTITION[] = {
  {DO_5, CROCHE}, {MI_5, CROCHE}, {SOL_5, CROCHE}, {MI_5, CROCHE},
  {DO_5, CROCHE}, {MI_5, CROCHE}, {SOL_5, NOIRE},
  {DO_5, CROCHE}, {FA_5, CROCHE}, {LA_5, CROCHE}, {FA_5, CROCHE},
  {DO_5, CROCHE}, {FA_5, CROCHE}, {LA_5, NOIRE},
  {RE_5, CROCHE}, {SOL_5, CROCHE}, {SI_5, CROCHE}, {SOL_5, CROCHE},
  {RE_5, CROCHE}, {SOL_5, CROCHE}, {SI_5, NOIRE},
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
