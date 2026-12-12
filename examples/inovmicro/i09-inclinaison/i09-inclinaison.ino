// Fiche I-Novmicro : mesurer l'inclinaison.
//
// D'après la fiche Mesurer l'inclinaison du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM, CC BY-SA 4.0.
// Jumeau du programme MicroPython i09-inclinaison de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i09-inclinaison
//
// Affiche sur l'écran, toutes les 200 ms, l'orientation de la carte et, en dessous, les accélérations
// selon les axes X, Y et Z en g (immobile, la norme vaut environ 1 g sous l'effet de la pesanteur ;
// à plat, écran vers le haut, Z vaut environ -1 g). Un bip retentit dès que la norme dépasse
// SEUIL_CHOC (1,5 g).
//
// Matériel : l'accéléromètre, l'écran et le haut-parleur de la carte, sur toutes les révisions.
// Aucun montage.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

constexpr float SEUIL_CHOC = 1.5f;
constexpr unsigned int FREQUENCE_BIP = 880;
constexpr unsigned long DUREE_BIP_MS = 80;
constexpr unsigned long PAUSE_MS = 200;

SteamiScreen ecran;
SteamiAccelerometer accelerometre;

void formaterAxe(char* tampon, size_t taille, char axe, float valeur) {
  char nombre[16];
  dtostrf(valeur, 1, 2, nombre);
  if (nombre[0] == '-') {
    snprintf(tampon, taille, "%c:%sg", axe, nombre);
  } else {
    snprintf(tampon, taille, "%c:+%sg", axe, nombre);
  }
}

void setup() {
  ecran.begin();
  accelerometre.begin();
}

void loop() {
  SteamiVector mesure = accelerometre.read();
  char ligneX[16];
  char ligneY[16];
  char ligneZ[16];
  formaterAxe(ligneX, sizeof(ligneX), 'X', mesure.x);
  formaterAxe(ligneY, sizeof(ligneY), 'Y', mesure.y);
  formaterAxe(ligneZ, sizeof(ligneZ), 'Z', mesure.z);

  ecran.clear();
  ecran.title("Inclinaison");
  ecran.text(accelerometre.orientation(), SteamiAt::CENTER);
  ecran.subtitle(ligneX, ligneY, ligneZ);
  ecran.show();

  if (accelerometre.strength() > SEUIL_CHOC) {
    tone(SPEAKER, FREQUENCE_BIP, DUREE_BIP_MS);
  }

  delay(PAUSE_MS);
}
