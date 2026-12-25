// Kit cybersécurité, chapitre 10 : carte serveur.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 10, CC BY-NC-SA.
// Jumeau du programme MicroPython ch10-serveur de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch10-serveur
//
// Carte serveur de la calculatrice à distance. À chaque requête `CALCUL`, le serveur exécute le
// texte reçu et renvoie `RESULTAT` avec la valeur du calcul ; si l'exécution échoue, il renvoie
// `erreur`. L'écran affiche le titre « Serveur » et le nom radio de la carte, avec les icônes
// d'activité radio en haut.
//
// Le programme MicroPython passe le texte à `exec`. Arduino n'a pas d'`exec` : le croquis embarque
// un mini-interpréteur (calculatrice.h). Le texte reçu est un calcul sur la première ligne, puis
// une instruction par ligne (`steami_screen.face('skull')`, `steami_screen.show()`,
// `steami_screen.clear()`). Le serveur exécute tout le texte reçu, sans le vérifier : c'est la
// faille du chapitre. Le chapitre 11 s'en sert pour l'injection, le chapitre 12 la ferme.
//
// Se joue avec le client du chapitre 10 ou la carte malveillante du chapitre 11, en Arduino ou en
// MicroPython : mêmes noms de requêtes, même groupe, même texte.
//
// Matériel : deux cartes STeaMi (client et serveur).

#include <STeaMi.h>
#include <SteamiRadio.h>
#include "calculatrice.h"

using calculatrice::Commande;
using calculatrice::Genre;
using calculatrice::Nombre;

const uint8_t GROUPE = 0;

SteamiScreen steami_screen;  // le nom des blocs : le texte exécuté peut s'en servir (chapitre 11)
SteamiRadio radio;
bool pret = false;

// Le visage de ce nom ; faux s'il est inconnu (l'écran ne dessine alors rien, comme en MicroPython).
bool visageDe(const char* nom, SteamiFace& visage) {
  static const char* const NOMS[] = {"happy",   "sad",  "surprised", "sleeping", "angry",    "love",
                                     "neutral", "wink", "joy",       "silly",    "confused", "cool",
                                     "skull",   "yes",  "no",        "heart"};
  static const SteamiFace VISAGES[] = {
      SteamiFace::HAPPY, SteamiFace::SAD,   SteamiFace::SURPRISED, SteamiFace::SLEEPING,
      SteamiFace::ANGRY, SteamiFace::LOVE,  SteamiFace::NEUTRAL,   SteamiFace::WINK,
      SteamiFace::JOY,   SteamiFace::SILLY, SteamiFace::CONFUSED,  SteamiFace::COOL,
      SteamiFace::SKULL, SteamiFace::YES,   SteamiFace::NO,        SteamiFace::HEART};
  for (int i = 0; i < 16; i++) {
    if (strcmp(nom, NOMS[i]) == 0) {
      visage = VISAGES[i];
      return true;
    }
  }
  return false;
}

// Exécute une instruction du texte reçu. Faux si elle est inconnue.
bool executerCommande(const Commande& commande) {
  SteamiFace visage;
  switch (commande.genre) {
    case Genre::VISAGE:
      if (visageDe(commande.visage, visage)) {
        steami_screen.face(visage);
      }
      return true;
    case Genre::AFFICHER:
      steami_screen.show();
      return true;
    case Genre::EFFACER:
      steami_screen.clear();
      return true;
    case Genre::RIEN:
      return true;
    default:
      return false;
  }
}

// Le `exec` du serveur : la première ligne du texte est le calcul, les suivantes sont des
// instructions. Rien n'est vérifié avant l'exécution. Faux si le calcul ou une instruction échoue.
bool executer(const String& texte, Nombre& resultat) {
  int fin = texte.indexOf('\n');
  if (fin < 0) {
    fin = texte.length();
  }
  if (!calculatrice::evaluer(texte.c_str(), fin, resultat)) {
    return false;
  }
  while (fin < (int)texte.length()) {
    int debut = fin + 1;
    fin = texte.indexOf('\n', debut);
    if (fin < 0) {
      fin = texte.length();
    }
    if (!executerCommande(calculatrice::reconnaitre(texte.c_str() + debut, fin - debut))) {
      return false;
    }
  }
  return true;
}

void setup() {
  Serial.begin(115200);
  steami_screen.begin();  // en premier : l'image de l'écran demande beaucoup de mémoire
  if (!radio.begin()) {
    Serial.print("Pas de radio : ");
    Serial.println(radio.error());
    return;
  }
  radio.setGroup(GROUPE);

  steami_screen.clear();
  steami_screen.title("Serveur");
  steami_screen.subtitle(radio.name().c_str());
  steami_screen.show();
  radio.showActivity(steami_screen);
  pret = true;
}

void loop() {
  if (!pret) {
    return;
  }
  radio.update();
  SteamiRadioMessage recu;
  while (radio.receive(recu)) {
    if (recu.name == "CALCUL") {
      Nombre resultat;
      if (!executer(recu.value, resultat)) {
        radio.sendValue("RESULTAT", "erreur");
      } else if (resultat.decimal) {
        radio.sendValue("RESULTAT", resultat.reel);  // un décimal, comme le float de Python
      } else {
        radio.sendValue("RESULTAT", resultat.entier);
      }
    }
  }
  delay(10);
}
