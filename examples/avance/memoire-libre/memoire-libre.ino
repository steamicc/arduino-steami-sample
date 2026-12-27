// Croquis de la page du wiki « Mémoire (docs/software/arduino/explorer/avance/memoire.md) ».

#include <malloc.h>  // mallinfo()
#include <unistd.h>  // sbrk()

#include <SteamiScreen.h>

SteamiScreen ecran;

// Symboles du script d'édition de liens, comme dans _sbrk() du cœur.
extern "C" char _estack;          // fin de la RAM
extern "C" char _Min_Stack_Size;  // 1 Ko gardé pour la pile : son adresse est sa valeur

// Mémoire libre : les blocs libérés dans le tas, plus la place où le tas peut
// encore grandir. _sbrk() ne le fait monter ni au-delà de la pile, ni dans le
// dernier Ko de la RAM : la plus basse de ces deux limites compte.
uint32_t memoireLibre() {
  struct mallinfo infos = mallinfo();
  char* hautDuTas = (char*)sbrk(0);
  char* limite = (char*)__get_MSP();
  char* finDuTas = &_estack - (uint32_t)&_Min_Stack_Size;
  if (finDuTas < limite) {
    limite = finDuTas;
  }
  return infos.fordblks + (limite - hautDuTas);
}

void setup() {
  Serial.begin(115200);
  uint32_t auDepart = memoireLibre();
  Serial.print("Libre au départ : ");
  Serial.print(auDepart);
  Serial.println(" octets");

  ecran.begin();  // réserve l'image de l'écran dans le tas
  uint32_t apresEcran = memoireLibre();
  Serial.print("Libre après ecran.begin() : ");
  Serial.print(apresEcran);
  Serial.println(" octets");
  Serial.print("Pris par l'écran : ");
  Serial.print(auDepart - apresEcran);
  Serial.println(" octets");

  struct mallinfo infos = mallinfo();
  Serial.print("Tas : ");
  Serial.print(infos.arena);
  Serial.print(" octets, dont ");
  Serial.print(infos.uordblks);
  Serial.println(" occupés");
}

void loop() {
}
