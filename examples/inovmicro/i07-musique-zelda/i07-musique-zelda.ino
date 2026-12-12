// Fiche I-Novmicro : composer une mélodie (The Legend of Zelda).
//
// D'après la fiche Composer une mélodie du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM,
// CC BY-SA 4.0.
// Jumeau du programme MicroPython i07-musique-zelda de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i07-musique-zelda
//
// Joue en boucle sur le buzzer le thème principal de The Legend of Zelda (Koji Kondo, 1986),
// transcrit sur 30 mesures en Sib majeur.
//
// tone(SPEAKER, frequence, dureeMs) lance la note et rend la main : la note s'arrête seule, d'où
// le delay() qui attend la fin de sa durée. Une fréquence de 0 coupe le buzzer avec noTone().
// Un petit silence de 30 ms sépare deux notes.
//
// Matériel : le buzzer de la carte, sur toutes les révisions. Aucun montage.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

// Fréquences des notes en hertz (Hz), 4e, 5e et 6e octaves avec bémols.
const uint32_t SILENCE = 0;
const uint32_t DO_4 = 262;
const uint32_t RE_4 = 294;
const uint32_t MI_BEMOL_4 = 311;
const uint32_t FA_4 = 349;
const uint32_t SOL_BEMOL_4 = 370;
const uint32_t SOL_4 = 392;
const uint32_t LA_BEMOL_4 = 415;
const uint32_t LA_4 = 440;
const uint32_t SI_BEMOL_4 = 466;
const uint32_t DO_5 = 523;
const uint32_t RE_BEMOL_5 = 554;
const uint32_t RE_5 = 587;
const uint32_t MI_BEMOL_5 = 622;
const uint32_t MI_5 = 659;
const uint32_t FA_5 = 698;
const uint32_t SOL_BEMOL_5 = 740;
const uint32_t SOL_5 = 784;
const uint32_t LA_BEMOL_5 = 831;
const uint32_t LA_5 = 880;
const uint32_t SI_BEMOL_5 = 932;
const uint32_t DO_6 = 1047;
const uint32_t RE_BEMOL_6 = 1109;

// Durées en millisecondes (ms), exprimées relativement à CROCHE et NOIRE.
const uint32_t CROCHE = 250;
const uint32_t NOIRE = 500;
const uint32_t DOUBLE_CROCHE = CROCHE / 2;            // 125 ms
const uint32_t TRIOLET_CROCHE = NOIRE / 3;            // 166 ms — une croche dans un triolet
const uint32_t CROCHE_POINTEE = CROCHE + DOUBLE_CROCHE;  // 375 ms
const uint32_t NOIRE_POINTEE = NOIRE + CROCHE;        // 750 ms
const uint32_t BLANCHE = 2 * NOIRE;                   // 1000 ms
const uint32_t BLANCHE_POINTEE = BLANCHE + NOIRE;     // 1500 ms

struct Note {
  uint32_t frequence;
  uint32_t dureeMs;
};

const Note PARTITION[] = {
  // Mesures 1-4 — intro tenue, dialogue Sib-Fa et Lab-Solb-La
  {SI_BEMOL_4, BLANCHE + CROCHE}, {FA_4, NOIRE}, {SI_BEMOL_4, CROCHE},
  {LA_BEMOL_4, DOUBLE_CROCHE}, {SOL_BEMOL_4, DOUBLE_CROCHE}, {LA_4, BLANCHE + NOIRE_POINTEE},
  {SI_BEMOL_4, BLANCHE + CROCHE}, {SOL_BEMOL_4, NOIRE}, {SI_BEMOL_4, CROCHE},
  {LA_4, DOUBLE_CROCHE}, {SOL_4, DOUBLE_CROCHE}, {LA_4, BLANCHE + NOIRE_POINTEE},
  // Mesures 5-6 — silences (basse seule sur le morceau original)
  {SILENCE, 2 * BLANCHE},
  {SILENCE, 2 * BLANCHE},
  // Mesures 7-8 — motif iconique aéré + descente grave en réponse
  {SI_BEMOL_4, CROCHE_POINTEE}, {SILENCE, DOUBLE_CROCHE},
  {FA_4, NOIRE}, {SILENCE, CROCHE},
  {SI_BEMOL_4, CROCHE_POINTEE},
  {DO_5, DOUBLE_CROCHE}, {RE_5, DOUBLE_CROCHE}, {MI_BEMOL_5, DOUBLE_CROCHE},
  {FA_5, CROCHE_POINTEE}, {SILENCE, CROCHE},
  {DO_4, DOUBLE_CROCHE}, {RE_4, DOUBLE_CROCHE}, {MI_BEMOL_4, DOUBLE_CROCHE}, {FA_4, CROCHE},
  {SILENCE, NOIRE_POINTEE},
  // Mesures 9-10 — répétition du motif (avec sa réponse grave)
  {SI_BEMOL_4, CROCHE_POINTEE}, {SILENCE, DOUBLE_CROCHE},
  {FA_4, NOIRE}, {SILENCE, CROCHE},
  {SI_BEMOL_4, CROCHE_POINTEE},
  {DO_5, DOUBLE_CROCHE}, {RE_5, DOUBLE_CROCHE}, {MI_BEMOL_5, DOUBLE_CROCHE},
  {FA_5, CROCHE_POINTEE}, {SILENCE, CROCHE},
  {DO_4, DOUBLE_CROCHE}, {RE_4, DOUBLE_CROCHE}, {MI_BEMOL_4, DOUBLE_CROCHE}, {FA_4, CROCHE},
  {SILENCE, NOIRE_POINTEE},
  // Mesures 11-12 — relance vers la culmination
  {SI_BEMOL_4, NOIRE}, {FA_4, NOIRE_POINTEE}, {SI_BEMOL_4, CROCHE_POINTEE},
  {DO_5, DOUBLE_CROCHE}, {RE_5, DOUBLE_CROCHE}, {MI_BEMOL_5, DOUBLE_CROCHE},
  {FA_5, BLANCHE_POINTEE + TRIOLET_CROCHE}, {SOL_BEMOL_5, TRIOLET_CROCHE},
  {LA_BEMOL_5, TRIOLET_CROCHE},
  // Mesures 13-14 — culmination Sib5 + redescente
  {SI_BEMOL_5, BLANCHE_POINTEE + TRIOLET_CROCHE}, {LA_BEMOL_5, TRIOLET_CROCHE},
  {SOL_BEMOL_5, TRIOLET_CROCHE},
  {LA_BEMOL_5, 2 * TRIOLET_CROCHE}, {SOL_BEMOL_5, TRIOLET_CROCHE}, {FA_5, BLANCHE_POINTEE},
  // Mesures 15-17 — développement descendant Mib-Réb-Do
  {MI_BEMOL_5, CROCHE_POINTEE}, {FA_5, DOUBLE_CROCHE}, {SOL_BEMOL_5, BLANCHE},
  {FA_5, CROCHE}, {MI_BEMOL_5, CROCHE},
  {RE_BEMOL_5, CROCHE_POINTEE}, {MI_BEMOL_5, DOUBLE_CROCHE}, {FA_5, BLANCHE},
  {MI_BEMOL_5, CROCHE}, {RE_5, CROCHE},
  {DO_5, CROCHE_POINTEE}, {RE_5, DOUBLE_CROCHE}, {MI_5, BLANCHE}, {SOL_5, NOIRE},
  // Mesure 18 — résolution sur Fa grave
  {FA_5, CROCHE}, {FA_4, BLANCHE + NOIRE_POINTEE},
  // Mesures 19-22 — reprise + ascension vers le sommet absolu (Do6, Réb6)
  {SI_BEMOL_4, NOIRE}, {FA_4, NOIRE_POINTEE}, {SI_BEMOL_4, CROCHE_POINTEE},
  {DO_5, DOUBLE_CROCHE}, {RE_5, DOUBLE_CROCHE}, {MI_BEMOL_5, DOUBLE_CROCHE},
  {FA_5, BLANCHE_POINTEE + TRIOLET_CROCHE}, {SOL_BEMOL_5, TRIOLET_CROCHE},
  {LA_BEMOL_5, TRIOLET_CROCHE},
  {SI_BEMOL_5, BLANCHE_POINTEE}, {RE_BEMOL_6, NOIRE},
  {DO_6, NOIRE}, {LA_5, BLANCHE}, {FA_5, NOIRE},
  // Mesures 23-26 — oscillations descendantes Solb-Sib-La-Fa
  {SOL_BEMOL_5, BLANCHE_POINTEE}, {SI_BEMOL_5, NOIRE},
  {LA_5, NOIRE}, {FA_5, BLANCHE_POINTEE},
  {SOL_BEMOL_5, BLANCHE_POINTEE}, {SI_BEMOL_5, NOIRE},
  {LA_5, NOIRE}, {FA_5, BLANCHE}, {RE_5, NOIRE},
  // Mesures 27-28 — descente diatonique Mib-Solb / Fa-Réb
  {MI_BEMOL_5, BLANCHE_POINTEE}, {SOL_BEMOL_5, NOIRE},
  {FA_5, NOIRE}, {RE_BEMOL_5, BLANCHE}, {SI_BEMOL_4, NOIRE},
  // Mesures 29-30 — coda identique aux mesures 17-18, conclusion sur Fa4 grave
  {DO_5, CROCHE_POINTEE}, {RE_5, DOUBLE_CROCHE}, {MI_5, BLANCHE}, {SOL_5, NOIRE},
  {FA_5, CROCHE}, {FA_4, BLANCHE + NOIRE_POINTEE},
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
