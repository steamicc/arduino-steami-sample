// Fiche I-Novmicro : découvrir les bases de MicroPython, le jeu de pile ou face.
//
// D'après la fiche Découvrir les bases de MicroPython du wiki du LAB (I-Novmicro #2), CC BY-SA 4.0.
// Jumeau du programme MicroPython t06-bases-micropython de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/t06-bases-micropython
//
// Choisir une couleur : A pour rouge, B pour bleu (les autres boutons sont ignorés). La LED montre ce
// choix, puis la carte tire une couleur au hasard et l'allume une seconde. La console série (115200
// bauds) écrit « Gagné ! » si les deux couleurs sont les mêmes, « Perdu ! » sinon, et la partie
// recommence.
//
// Matériel : les boutons A et B et la LED de la carte, sur toutes les révisions. Aucun montage.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

constexpr unsigned long DUREE_CHOIX_MS = 500;
constexpr unsigned long DUREE_TIRAGE_MS = 1000;
constexpr unsigned long PAUSE_MS = 500;

SteamiLed leds;
SteamiButtons boutons;

SteamiLed::Color lireChoix() {
  while (true) {
    SteamiButton bouton = boutons.waitForPress();
    // L'instant de l'appui change à chaque partie : il rend le tirage imprévisible.
    if (bouton == SteamiButton::A) {
      randomSeed(micros());
      return SteamiLed::RED;
    }
    if (bouton == SteamiButton::B) {
      randomSeed(micros());
      return SteamiLed::BLUE;
    }
  }
}

void montrer(SteamiLed::Color couleur, unsigned long dureeMs) {
  leds.on(couleur);
  delay(dureeMs);
  leds.off();
}

void setup() {
  Serial.begin(115200);
  boutons.begin();
}

void loop() {
  Serial.println("Rouge (A) ou bleu (B) ?");
  SteamiLed::Color choix = lireChoix();
  montrer(choix, DUREE_CHOIX_MS);
  delay(PAUSE_MS);

  SteamiLed::Color tirage = random(2) == 0 ? SteamiLed::RED : SteamiLed::BLUE;
  montrer(tirage, DUREE_TIRAGE_MS);
  if (choix == tirage) {
    Serial.println("Gagné !");
  } else {
    Serial.println("Perdu !");
  }
  delay(PAUSE_MS);
}
