// Kit cybersécurité, chapitre 4 : carte serveur.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 4, CC BY-NC-SA.
// Jumeau du programme MicroPython ch04-serveur de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch04-serveur
//
// Carte serveur (la banque). À chaque requête `demande_solde`, le serveur cherche l'identifiant
// reçu dans la liste IDENTIFIANTS et renvoie `reponse_solde` avec le solde de même position dans
// la liste SOLDES ; si l'identifiant est inconnu, il renvoie -999 (un nombre, comme le programme
// MicroPython). Les soldes sont écrits en lettres, ce qui prépare le chapitre 6. L'écran affiche
// le titre « Serveur » et le nom radio de la carte, avec les icônes d'activité radio en haut.
//
// Se joue avec la carte client de ce chapitre, en Arduino ou en MicroPython : mêmes noms de
// requêtes, même groupe.
//
// Matériel : deux cartes STeaMi (client et serveur).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
const int NB_COMPTES = 4;
const char* const IDENTIFIANTS[NB_COMPTES] = {"abcdef", "ghijkl", "mnopqr", "stuvwx"};
const char* const SOLDES[NB_COMPTES] = {"cent vingt cinq", "quarante six",
                                        "mille trois cents quarante quatre", "trois"};

SteamiScreen ecran;
SteamiRadio radio;
bool pret = false;

// Position de l'identifiant dans la liste, -1 s'il est inconnu (le `try` du programme MicroPython).
int positionDe(const String& identifiant) {
  for (int i = 0; i < NB_COMPTES; i++) {
    if (identifiant == IDENTIFIANTS[i]) {
      return i;
    }
  }
  return -1;
}

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image de l'écran demande beaucoup de mémoire
  if (!radio.begin()) {
    Serial.print("Pas de radio : ");
    Serial.println(radio.error());
    return;
  }
  radio.setGroup(GROUPE);

  ecran.clear();
  ecran.title("Serveur");
  ecran.subtitle(radio.name().c_str());
  ecran.show();
  radio.showActivity(ecran);
  pret = true;
}

void loop() {
  if (!pret) {
    return;
  }
  radio.update();
  SteamiRadioMessage recu;
  while (radio.receive(recu)) {
    if (recu.name == "demande_solde") {
      int position = positionDe(recu.value);
      if (position >= 0) {
        radio.sendValue("reponse_solde", SOLDES[position]);
      } else {
        radio.sendValue("reponse_solde", -999);
      }
    }
  }
  delay(10);
}
