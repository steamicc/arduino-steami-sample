// Kit cybersécurité, chapitre 12 : carte serveur.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 12, CC BY-NC-SA.
// Jumeau du programme MicroPython ch12-serveur de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch12-serveur
//
// Carte serveur filtré : le serveur du chapitre 10, qui ne fait plus confiance au texte reçu. La
// fonction `estValide` rend vrai seulement si chaque caractère du texte est dans `0123456789+-/*()`.
// Le serveur exécute le calcul de la requête `CALCUL` seulement si `estValide` est vraie ; sinon il
// renvoie `erreur`, sans rien exécuter. Un calcul simple (`3*(2+7)`) est exécuté comme au chapitre
// 10 ; le texte injecté du chapitre 11 (lettres, point, guillemets, sauts de ligne) est refusé et
// aucune tête de mort ne s'affiche. L'écran affiche le titre « Serveur » et le nom radio de la
// carte, avec les icônes d'activité radio en haut.
//
// Le mini-interpréteur (calculatrice.h) et la fonction `executer` sont ceux du chapitre 10 : la
// seule différence est le filtre `estValide`, appelé avant `executer`.
//
// Se joue avec le client du chapitre 10 ou la carte malveillante du chapitre 11, en Arduino ou en
// MicroPython : mêmes noms de requêtes, même groupe, même texte.
//
// Matériel : deux cartes STeaMi (client du chapitre 10 ou malveillante, et serveur).

#include <STeaMi.h>
#include <SteamiRadio.h>
#include "calculatrice.h"

using calculatrice::Commande;
using calculatrice::Genre;
using calculatrice::Nombre;

const uint8_t GROUPE = 0;
const char* const CARACTERES_AUTORISES = "0123456789+-/*()";

// Le nom des blocs : sans le filtre, le texte exécuté pourrait s'en servir (chapitre 11).
SteamiScreen steami_screen;
SteamiRadio radio;
bool pret = false;

// Vrai si tous les caractères du texte sont des chiffres, des opérateurs ou des parenthèses.
bool estValide(const String& chaine) {
  for (unsigned int i = 0; i < chaine.length(); i++) {
    char c = chaine[i];
    if (c == '\0' || strchr(CARACTERES_AUTORISES, c) == nullptr) {
      return false;
    }
  }
  return true;
}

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
// instructions. Faux si le calcul ou une instruction échoue. Elle est appelée seulement après le
// filtre `estValide`.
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
      if (!estValide(recu.value) || !executer(recu.value, resultat)) {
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
