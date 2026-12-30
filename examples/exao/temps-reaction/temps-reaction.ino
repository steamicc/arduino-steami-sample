// ExAO : mesurer son temps de réaction (son ou lumière, avec ou sans distraction).
//
// D'après la fiche Temps de réaction d'une demi-seconde et la fiche Distraction et
// temps de réaction du projet The Dexter Lab (Wiki@LAB), CC BY-SA 4.0.
//
// Au repos, la croix directionnelle règle l'expérience : DROITE ou GAUCHE change le
// signal (son ou lumière : la LED verte de la carte), HAUT ou BAS dit si l'essai se
// fait avec une distraction (un téléphone, une conversation...), « oui » ou « non ».
// Le bouton A lance une série de 5 essais, avec les réglages figés pour toute la
// série. Un essai : attente au hasard de 2 à 5 secondes, puis le signal (un bip, ou
// la LED allumée 0,2 seconde), puis appui sur A le plus vite possible. L'écran donne
// le temps de réaction en millisecondes, et la moyenne de la série à la fin. L'appui
// qui lance la série ne compte pas comme réponse.
//
// Un appui avant le signal, ou moins de 100 ms après (c'est une anticipation, pas une
// réaction), affiche « Trop tôt » : l'essai n'est pas enregistré et recommence. Sans
// appui dans les 3 secondes : « Pas de réponse », l'essai recommence. Comparer le son
// et la lumière, ou avec et sans distraction, demande des séries séparées : aucune
// moyenne n'est faite entre des réglages différents.
//
// Chaque essai valable est écrit dans le fichier du disque USB de la carte,
// REACTION.CSV, et sur la console série : essai;signal;distraction;temps_ms (essai de
// 1 à 5 dans la série). La puce de la carte ne garde qu'un seul fichier, partagé avec
// les autres programmes : si un autre fichier est là, l'écran le dit (B l'efface, A
// continue sans fichier). Les nouveaux essais s'ajoutent à la suite, même après un
// redémarrage (une ligne vide sépare les séries de deux démarrages) ; pour repartir
// d'un fichier vide, tenir le bouton B pendant le démarrage jusqu'au message
// « Effacement ». Pour voir le fichier sur le lecteur STEAMI, débrancher le câble USB,
// et aussi la batterie si elle est branchée, puis rebrancher (le bouton Reset ne
// suffit pas). Sans fichier (pas de disque, écriture refusée, ou choix « sans
// fichier »), l'écran indique « 3/5 sans fich. » et les essais continuent, visibles
// sur la console.
//
// Ne pas toucher la croix pendant un essai : le temps serait allongé de quelques
// dizaines de millisecondes (la lecture du bouton A attend alors la croix).
//
// Exactitude : le temps est celui que le programme voit en lisant le bouton, avec le
// délai du bip ou de la LED ; son exactitude reste à mesurer. Le temps de réaction
// varie d'un essai à l'autre : se fier à la moyenne d'au moins une série, pas à un
// essai seul.
//
// Matériel : la carte seule (bouton A, croix directionnelle, LED, buzzer, écran,
// disque USB), sur toutes les révisions.
//
// Fichiers à garder ensemble : releve.h et releve.cpp doivent rester dans le dossier
// du croquis, à côté de temps-reaction.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/temps-reaction de micropython-steami-sample. Le
// fichier d'un langage se continue dans l'autre.

#include <SteamiButtons.h>
#include <SteamiLed.h>
#include <SteamiScreen.h>

#include "releve.h"

const int ESSAIS_PAR_SERIE = 5;
const uint32_t ATTENTE_MIN_MS = 2000;
const uint32_t ATTENTE_MAX_MS = 5000;
const uint32_t SIGNAL_MS = 200;
const uint32_t DELAI_MS = 3000;
const int REACTION_MIN_MS = 100;
const uint32_t MESSAGE_MS = 2000;
const uint32_t FIN_MS = 4000;
const uint32_t PAUSE_MS = 2;
const int REFUSE = -1;  // essai à recommencer

SteamiScreen ecran;
SteamiButtons boutons;
SteamiLed led;
Recorder releve(ecran, boutons);

struct Reglages {
  bool son;  // faux : lumière
  bool distraction;
};
Reglages reglages = {true, false};

// Le signal est dans le titre, la distraction sur la dernière ligne. L'écran de 128 px
// (V1a, V1b) la coupe après 13 caractères : sans les deux-points.
void afficher(const Reglages& serie, const char* valeur, const char* detail,
              const char* unite = nullptr) {
  const char* distraction = serie.distraction ? "distrait : oui" : "distrait : non";
  if (ecran.width() < 200) {
    distraction = serie.distraction ? "distrait oui" : "distrait non";
  }
  ecran.clear();
  ecran.title(serie.son ? "Son" : "Lumière");
  ecran.value(valeur, unite);
  ecran.subtitle(detail, distraction);
  ecran.show();
}

void afficherTemps(const Reglages& serie, int temps, const char* detail) {
  char valeur[12];
  snprintf(valeur, sizeof(valeur), "%d", temps);
  afficher(serie, valeur, detail, "ms");
}

// Règle le signal et la distraction avec la croix, jusqu'à l'appui sur A.
void repos() {
  // Les appuis d'avant ne comptent pas.
  for (SteamiButton bouton : {SteamiButton::A, SteamiButton::UP, SteamiButton::DOWN,
                              SteamiButton::LEFT, SteamiButton::RIGHT}) {
    boutons.wasPressed(bouton);
  }
  afficher(reglages, "--", "A : démarrer");
  while (!boutons.wasPressed(SteamiButton::A)) {
    if (boutons.wasPressed(SteamiButton::RIGHT) || boutons.wasPressed(SteamiButton::LEFT)) {
      reglages.son = !reglages.son;
      afficher(reglages, "--", "A : démarrer");
    }
    if (boutons.wasPressed(SteamiButton::UP) || boutons.wasPressed(SteamiButton::DOWN)) {
      reglages.distraction = !reglages.distraction;
      afficher(reglages, "--", "A : démarrer");
    }
    delay(PAUSE_MS * 10);
  }
  randomSeed(micros());  // l'instant de l'appui change à chaque fois
}

// Dit pourquoi l'essai ne compte pas ; rend REFUSE.
int refuser(const Reglages& serie, const char* message) {
  led.off();
  afficher(serie, "--", message);
  Serial.println(message);
  delay(MESSAGE_MS);
  return REFUSE;
}

// Un essai : rend le temps en ms, ou REFUSE (« Trop tôt » ou « Pas de réponse » déjà
// dit).
int essayer(const Reglages& serie) {
  boutons.wasPressed(SteamiButton::A);
  afficher(serie, "...", "Attendre...");
  uint32_t debut = millis();
  uint32_t attente = random(ATTENTE_MIN_MS, ATTENTE_MAX_MS + 1);
  while (millis() - debut < attente) {
    if (boutons.wasPressed(SteamiButton::A)) {
      return refuser(serie, "Trop tôt");
    }
    delay(PAUSE_MS);
  }
  if (serie.son) {
    tone(SPEAKER, 880, SIGNAL_MS);  // le bip s'arrête seul
  } else {
    led.on(SteamiLed::GREEN);
  }
  uint32_t depart = millis();
  bool allumee = !serie.son;
  while (millis() - depart < DELAI_MS) {
    if (boutons.wasPressed(SteamiButton::A)) {
      int temps = millis() - depart;
      if (temps < REACTION_MIN_MS) {
        return refuser(serie, "Trop tôt");
      }
      led.off();
      return temps;
    }
    if (allumee && millis() - depart >= SIGNAL_MS) {
      led.off();
      allumee = false;
    }
    delay(PAUSE_MS);
  }
  return refuser(serie, "Pas de réponse");
}

// Écrit un essai valable dans le fichier. Faux s'il n'est que sur la console.
bool enregistrer(const Reglages& serie, int numero, int temps) {
  char ligne[40];
  snprintf(ligne, sizeof(ligne), "%d;%s;%s;%d", numero, serie.son ? "son" : "lumiere",
           serie.distraction ? "oui" : "non", temps);
  return releve.record(ligne);
}

void faireSerie() {
  const Reglages serie = reglages;
  int somme = 0;
  int faits = 0;
  while (faits < ESSAIS_PAR_SERIE) {
    int temps = essayer(serie);
    if (temps == REFUSE) {
      continue;
    }
    faits++;
    somme += temps;
    bool ecrit = enregistrer(serie, faits, temps);
    char numero[24];
    snprintf(numero, sizeof(numero), "%d/%d%s", faits, ESSAIS_PAR_SERIE,
             ecrit ? "" : " sans fich.");
    afficherTemps(serie, temps, numero);
    delay(MESSAGE_MS);
  }
  afficherTemps(serie, somme / faits, "moyenne");
  delay(FIN_MS);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  releve.begin("REACTION", "essai;signal;distraction;temps_ms");
}

void loop() {
  repos();
  faireSerie();
}
