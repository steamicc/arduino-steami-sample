// ExAO : suivre l'ensoleillement au fil d'une journée avec un module Light Sensor.
//
// D'après la fiche Étudier un panneau solaire sur une journée et la fiche Étudier
// l'énergie de la lumière du projet The Dexter Lab (Wiki@LAB), CC BY-SA 4.0.
//
// L'écran montre la lumière reçue par le module, en pourcentage, mise à jour chaque
// seconde. Le bouton A démarre le relevé : une mesure tout de suite, puis une toutes
// les 2 minutes (PERIODE_S). Un nouvel appui sur A met le relevé en pause, un autre le
// reprend. Le temps continue pendant la pause, et les mesures restent sur les mêmes
// instants : après une reprise, la suivante peut donc attendre jusqu'à 2 minutes.
//
// Chaque mesure est écrite dans le fichier du disque USB de la carte, SOLEIL.CSV, et
// sur la console série : temps_s;lumiere_pct (secondes depuis le premier appui sur A,
// pauses comprises). La puce de la carte ne garde qu'un seul fichier, partagé avec les
// autres programmes : si un autre fichier est là, l'écran le dit (B l'efface, A
// continue sans fichier). Les mesures s'ajoutent à la suite après un redémarrage : une
// ligne vide sépare les deux relevés, le temps repart de 0, et il faut appuyer de
// nouveau sur A. Pour repartir d'un fichier vide, tenir le bouton B pendant le
// démarrage jusqu'au message « Effacement ». Pour voir le fichier sur le lecteur
// STEAMI, débrancher le câble USB, et aussi la batterie si elle est branchée, puis
// rebrancher (le bouton Reset ne suffit pas).
//
// Le fichier est limité à 16 000 octets, tous relevés cumulés : au moins 1 229 mesures
// (13 octets pour la ligne la plus longue), soit 40 heures sans interruption. Pour deux
// relevés d'une journée, partir d'un fichier vide. Quand il est plein, l'écran indique
// « fichier plein », rien n'est réessayé, et les mesures continuent sur la console
// seulement : copier le fichier, puis l'effacer avec B au démarrage.
//
// Sans fichier (pas de disque, écriture refusée, ou choix « sans fichier »), l'écran
// indique « sans fichier » et les mesures continuent sur la console. Après une écriture
// refusée, le programme essaie de nouveau à la mesure suivante.
//
// Module débranché : l'écran affiche « -- » et le relevé reprend seul au rebranchement.
// Si le module ne répond pas à l'instant d'une mesure, le programme essaie encore
// pendant 5 secondes, et temps_s donne l'instant réel ; ensuite, cette mesure manque
// dans le fichier. Un débranchement de quelques secondes entre deux mesures ne laisse
// aucune trace dans le fichier : remettre alors le module exactement à la même place,
// sinon la suite du relevé ne se compare plus au début.
//
// Ce que dit la mesure : le pourcentage est une fraction de la plus grande valeur que
// le module sait donner. Ce n'est ni un éclairement en lux, ni une énergie ; il sert à
// comparer des moments mesurés avec le même module, posé au même endroit et dans la
// même direction. Si la courbe reste plate à sa valeur la plus haute en plein soleil,
// le module est peut-être saturé : le mettre derrière une feuille de papier blanc, la
// même pendant tout le relevé, et recommencer.
//
// Matériel : le module Light Sensor du kit Jacdac A de KittenBot, branché sur le
// connecteur Jacdac de la carte. Toutes les révisions de la carte conviennent. Protéger
// la carte de la pluie et du soleil direct : seul le module doit être exposé.
//
// Fichiers à garder ensemble : releve.h et releve.cpp doivent rester dans le dossier du
// croquis, à côté de ensoleillement.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/ensoleillement de micropython-steami-sample. Le
// fichier d'un langage se continue dans l'autre.

#include <SteamiButtons.h>
#include <SteamiJacdac.h>
#include <SteamiScreen.h>

#include "releve.h"

const uint32_t PERIODE_S = 120;  // une mesure écrite toutes les 120 secondes
// Sans réponse du module à l'instant prévu : nouveaux essais pendant ce temps.
const uint32_t ESSAIS_MS = 5000;
const uint32_t AFFICHAGE_MS = 1000;
const uint32_t PAUSE_MS = 20;

enum Etat { ARRET, RELEVE, PAUSE };
// Ce que fait A, pour chaque état
const char* const ACTIONS[] = {"A : démarrer", "A : pause", "A : reprendre"};

SteamiScreen ecran;
SteamiButtons boutons;
JacdacLightSensor capteur;
Recorder releve(ecran, boutons);

// Ce que montre l'écran : 14 caractères au plus par ligne du bas, 13 sur la dernière.
struct Page {
  char valeur[16];
  char detail[24];  // vide : une seule ligne en bas
  const char* action;
};
Page page = {};

Etat etat = ARRET;
char valeur[16] = "";   // la lumière en pourcentage, en texte ; vide sans module
uint64_t tempsMs = 0;   // depuis le premier démarrage, pauses comprises
uint64_t echeance = 0;  // de la prochaine mesure, sur la même horloge
uint32_t ecrites = 0;
bool attendue = false;  // la mesure prévue n'a pas encore eu de réponse, on essaie de nouveau
uint32_t avant = 0;     // heure du tour précédent
uint32_t lecture = 0;   // heure de la dernière lecture du module

// Le premier multiple de la période après temps : un retard ne décale pas les suivantes.
uint64_t prochaineEcheance(uint64_t temps) {
  const uint64_t periodeMs = PERIODE_S * 1000ULL;
  return (temps / periodeMs + 1) * periodeMs;
}

// Lit la lumière. Faux, et valeur vide, si le module est absent ou débranché.
bool lire() {
  float lumiere = capteur.lightLevel();
  if (isnan(lumiere)) {
    valeur[0] = '\0';
    return false;
  }
  formatNumber(lumiere, 1, valeur);
  return true;
}

// Redessine l'écran, seulement si quelque chose a changé.
void afficher() {
  Page nouvelle = {};
  strcpy(nouvelle.valeur, valeur);
  nouvelle.action = ACTIONS[etat];
  if (!releve.ready()) {
    strcpy(nouvelle.detail, releve.full() ? "fichier plein" : "sans fichier");
  } else if (etat == RELEVE) {
    snprintf(nouvelle.detail, sizeof(nouvelle.detail), "%lu mesure%s", (unsigned long)ecrites,
             ecrites > 1 ? "s" : "");
  } else if (etat == PAUSE) {
    strcpy(nouvelle.detail, "en pause");
  }
  if (nouvelle.action == page.action && strcmp(nouvelle.valeur, page.valeur) == 0 &&
      strcmp(nouvelle.detail, page.detail) == 0) {
    return;
  }
  page = nouvelle;
  ecran.clear();
  ecran.title("Soleil");
  if (page.valeur[0] == '\0') {
    ecran.value("--");
  } else {
    ecran.value(page.valeur, "%");
  }
  if (page.detail[0] == '\0') {
    ecran.subtitle(page.action);
  } else {
    ecran.subtitle(page.detail, page.action);
  }
  ecran.show();
}

void changerEtat() {
  if (etat == RELEVE) {
    etat = PAUSE;
    return;
  }
  if (etat == PAUSE) {
    echeance = prochaineEcheance(tempsMs);
  }
  attendue = false;
  etat = RELEVE;
}

void enregistrer() {
  char ligne[40];
  // La carte n'écrit pas les nombres de 64 bits : les secondes tiennent dans 32.
  snprintf(ligne, sizeof(ligne), "%lu;%s", (unsigned long)(tempsMs / 1000), valeur);
  releve.retry();  // après une écriture refusée : un nouvel essai par mesure
  if (releve.record(ligne)) {
    ecrites++;
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  releve.begin("SOLEIL", "temps_s;lumiere_pct");
  lire();  // la recherche du module (0,6 s) se fait ici, avant l'appui sur A
  boutons.wasPressed(SteamiButton::A);  // un appui pendant le démarrage ne compte pas
  afficher();
  avant = lecture = millis();
}

void loop() {
  uint32_t maintenant = millis();
  if (etat != ARRET) {
    // Additionner de petits écarts : le temps reste juste même quand millis() repart de 0.
    tempsMs += maintenant - avant;
  }
  avant = maintenant;

  if (boutons.wasPressed(SteamiButton::A)) {
    changerEtat();
    afficher();
  }

  bool prevue = etat == RELEVE && tempsMs >= echeance;
  if ((prevue && !attendue) || maintenant - lecture >= AFFICHAGE_MS) {
    lecture = maintenant;
    bool lue = lire();
    if (prevue) {
      attendue = !lue && tempsMs - echeance < ESSAIS_MS;
      if (!attendue) {
        echeance = prochaineEcheance(tempsMs);
      }
      if (lue) {
        enregistrer();
      }
    }
    afficher();
  }
  delay(PAUSE_MS);
}
