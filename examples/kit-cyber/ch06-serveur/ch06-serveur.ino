// Kit cybersécurité, chapitre 6 : carte serveur.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 6, CC BY-NC-SA.
// Jumeau du programme MicroPython ch06-serveur de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch06-serveur
//
// Carte serveur avec chiffrement de César. Même croquis qu'au chapitre 4, mais le nom et la
// valeur de chaque message sont déchiffrés à la réception et chiffrés à l'envoi avec le bloc de
// César (décalage de 3, le même que sur le client). Si l'identifiant est inconnu, le serveur
// répond `erreur` (chiffré). L'écran affiche le titre « Serveur » et le nom radio de la carte,
// avec les icônes d'activité radio en haut.
//
// steamiCaesar() de la bibliothèque STeaMi donne le même texte que le bloc de César et que
// l'aide du programme MicroPython : une carte Arduino et une carte MicroPython se comprennent.
//
// Matériel : trois cartes STeaMi (client, serveur et malveillante).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
const int DECALAGE = 3;
const int NB_COMPTES = 4;
const char* const IDENTIFIANTS[NB_COMPTES] = {"abcdef", "ghijkl", "mnopqr", "stuvwx"};
const char* const SOLDES[NB_COMPTES] = {"cent vingt cinq", "quarante six",
                                        "mille trois cents quarante quatre", "trois"};

SteamiScreen ecran;
SteamiRadio radio;
bool pret = false;

String chiffrer(const String& texte) {
  return steamiCaesar(texte, DECALAGE, true);
}

String dechiffrer(const String& texte) {
  return steamiCaesar(texte, DECALAGE, false);
}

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
    if (recu.name.length() > 0 && dechiffrer(recu.name) == "demande_solde") {
      int position = positionDe(dechiffrer(recu.value));
      if (position >= 0) {
        radio.sendValue(chiffrer("reponse_solde"), chiffrer(SOLDES[position]));
      } else {
        radio.sendValue(chiffrer("reponse_solde"), chiffrer("erreur"));
      }
    }
  }
  delay(10);
}
