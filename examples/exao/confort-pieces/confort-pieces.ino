// ExAO : suivre la température et l'humidité d'une pièce pendant plusieurs heures.
//
// D'après la fiche Étudier l'isolation des murs et les îlots de fraîcheur du projet
// SteamCity (Wiki@LAB), CC BY-SA 4.0.
//
// Pour comparer une pièce aérée et une pièce non aérée : une carte par pièce, avec ce
// même programme, posée à 1,5 m du sol et à 1 m au moins des radiateurs et des
// fenêtres. Au démarrage, l'écran montre la température et l'humidité de l'air.
// ATTENDRE QUE LA TEMPÉRATURE AFFICHÉE NE CHANGE PLUS (une dizaine de minutes), puis
// appuyer sur A : le relevé démarre, avec une mesure tout de suite, puis une toutes
// les 10 minutes (PERIODE_S). Un nouvel appui sur A met le relevé en pause, un autre
// le reprend ; le temps continue pendant la pause.
//
// Tant que la carte n'est pas chaude, les mesures sont fausses : la température est
// trop basse (jusqu'à 5 °C environ) et l'humidité trop haute. Après une coupure de
// courant, le relevé reprend avant que la carte soit chaude : dans l'exploitation,
// écarter les deux premières lignes de chaque reprise (la colonne reprise augmente
// de 1).
//
// Température : la carte chauffe, et son capteur indique plus que l'air. Le programme
// retire ECART_C. 4,7 °C est un ordre de grandeur mesuré sur V1c : l'écart se règle
// CARTE PAR CARTE, avec un thermomètre posé à côté, sans la toucher :
// 1. laisser le programme tourner jusqu'à ce que la température affichée ne change
//    plus ;
// 2. faire la différence : température affichée moins température du thermomètre ;
// 3. ajouter cette différence (négative si la carte affiche moins) à ECART_C.
// Refaire ce réglage en passant de MicroPython à Arduino : la carte peut chauffer
// autrement.
//
// Si la carte garde un étalonnage de température dans sa zone de configuration, ce
// programme ne l'utilise pas (et ne l'efface pas) : ECART_C est la seule correction,
// pour la température et pour l'humidité.
//
// Humidité : l'air réchauffé par la carte paraît plus sec. Le programme recalcule
// l'humidité relative à la température de l'air (formule de Magnus) ; elle dépend donc
// aussi du réglage d'ECART_C. Avant de comparer deux pièces, laisser les cartes côte à
// côte et noter la différence entre leurs mesures.
//
// Chaque mesure est écrite dans le fichier du disque USB de la carte, CONFORT.CSV, et
// sur la console série : temps_s;reprise;temperature_c;humidite_pct. temps_s compte
// les secondes depuis le premier appui sur A, pauses comprises ; reprise vaut 0, puis
// 1 de plus à chaque redémarrage. Noter l'heure du départ. Après une coupure de
// courant, le relevé reprend seul au bout de 30 secondes, et la durée de la coupure
// n'est pas comptée : noter aussi l'heure de la reprise. A pendant ces 30 secondes
// arrête la reprise.
//
// La puce de la carte ne garde qu'un seul fichier, partagé avec les autres
// programmes : si un autre fichier est là, l'écran le dit (B l'efface, A continue sans
// fichier). Pendant un relevé, la carte ne sert donc à rien d'autre. Pour repartir
// d'un fichier vide, tenir le bouton B pendant le démarrage jusqu'au message
// « Effacement ». Le fichier est limité à 16 000 octets : environ cinq jours à une
// mesure toutes les 10 minutes. Quand il est plein, l'écran affiche « Fichier plein »
// et le relevé s'arrête : copier le fichier, puis l'effacer avec B au démarrage.
//
// Pour copier le fichier : appuyer sur A (pause), attendre que l'écran n'indique plus
// de ligne en attente, puis débrancher le câble USB, et aussi la batterie si elle est
// branchée, et rebrancher à l'ordinateur (le bouton Reset ne suffit pas). Le fichier
// est sur le lecteur STEAMI. Appuyer sur A pendant les 30 secondes pour que le relevé
// ne reprenne pas.
//
// L'écran signale aussi : « Capteur muet » (la case reste vide dans le fichier ; si le
// message est là dès le démarrage, redémarrer la carte), « 2 en attente » (lignes
// refusées par le disque, que le programme essaie de nouveau d'écrire), « 1 perdue »
// (ligne qui ne sera jamais écrite), « Sans fichier » (rien ne s'enregistre jusqu'au
// redémarrage, les mesures sont seulement sur la console).
//
// Matériel : la carte seule (capteurs de température et d'humidité, écran, boutons A
// et B, disque USB), sur toutes les révisions ; l'écart de 4,7 °C n'a été mesuré que
// sur V1c. Alimenter la carte par un chargeur USB.
//
// Fichiers à garder ensemble : releve.h, releve.cpp, suivi.h et suivi.cpp doivent rester
// dans le dossier du croquis, à côté de confort-pieces.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/confort-pieces de micropython-steami-sample. Le
// fichier d'un langage se continue dans l'autre.

#include <SteamiBoard.h>
#include <SteamiButtons.h>
#include <SteamiHumidity.h>
#include <SteamiScreen.h>
#include <SteamiTemperature.h>

#include "suivi.h"

const uint32_t PERIODE_S = 600;  // une mesure écrite toutes les 10 minutes
// Ce que la carte indique de plus que l'air, en °C : à régler carte par carte avec un
// thermomètre.
const float ECART_C = 4.7;
const uint32_t AFFICHAGE_MS = 2000;
const uint32_t PAUSE_MS = 20;

SteamiScreen ecran;
SteamiButtons boutons;
SteamiTemperature thermometre;
SteamiHumidity hygrometre;
LongRecorder suivi(ecran, boutons);

float temperature = NAN;  // de l'air, en °C
float humidite = NAN;     // de l'air, en %
uint32_t lecture = 0;     // heure de la dernière mesure

struct Page {
  char titre[24];
  char valeur[16];
  char mesure[24];
  char etat[24];
};
Page page;
bool redessiner = true;

// Remet le capteur sans correction : celle de la zone de configuration s'ajouterait à
// ECART_C. La zone de configuration n'est pas modifiée.
void retirerEtalonnage() {
  if (!thermometre.begin()) {
    return;
  }
  if (Steami.isV1c()) {
    if (Steami.bme280() != nullptr) {
      Steami.bme280()->setTemperatureOffset(0);
    }
  } else if (strcmp(thermometre.chip(), steamiChipName(SteamiChip::WSEN_HIDS)) == 0) {
    if (Steami.wsenHids() != nullptr) {
      Steami.wsenHids()->setTemperatureOffset(0);
    }
  } else if (Steami.wsenPads() != nullptr) {
    Steami.wsenPads()->setTemperatureOffset(0);
  }
}

// L'humidité relative à la température de l'air, pour une humidité lue à lueC (Magnus).
float humiditeCorrigee(float humiditeLue, float lueC, float airC) {
  float corrigee =
      humiditeLue * expf(17.625f * lueC / (243.04f + lueC) - 17.625f * airC / (243.04f + airC));
  return corrigee > 100 ? 100 : corrigee;  // NAN reste NAN
}

// Lit la température de l'air et son humidité ; NAN pour ce que le capteur ne donne pas.
void lire() {
  float lueC = thermometre.read();
  temperature = lueC - ECART_C;
  humidite = humiditeCorrigee(hygrometre.read(), lueC, temperature);
  lecture = millis();
}

void enregistrer() {
  char texteTemperature[16];
  char texteHumidite[16];
  char ligne[40];
  formatNumber(temperature, 1, texteTemperature);
  formatNumber(humidite, 1, texteHumidite);
  snprintf(ligne, sizeof(ligne), "%s;%s", texteTemperature, texteHumidite);
  suivi.record(ligne);
}

void ecrireDuree(char* texte, size_t taille, unsigned long secondes) {
  unsigned long minutes = secondes / 60;
  if (minutes < 60) {
    snprintf(texte, taille, "%lu min", minutes);
  } else {
    snprintf(texte, taille, "%lu h %02lu min", minutes / 60, minutes % 60);
  }
}

// L'écran de 128 px (V1a, V1b) coupe un titre ou une dernière ligne de plus de 13 caractères.
bool petitEcran() { return ecran.width() < 200; }

// Le titre signale ce qui empêche d'écrire.
void ecrireTitre(char* texte, size_t taille) {
  unsigned long perdues = suivi.lost();
  if (!suivi.ready()) {
    snprintf(texte, taille, "Sans fichier");
  } else if (suivi.waiting() > 0) {
    snprintf(texte, taille, "%d en attente", suivi.waiting());
  } else if (perdues > 0) {
    snprintf(texte, taille, "%lu perdue%s", perdues, perdues > 1 ? "s" : "");
  } else {
    snprintf(texte, taille, "Confort");
  }
}

// Les deux lignes du bas (14 caractères au plus, 13 sur la dernière).
void ecrireDetails(Page& nouvelle) {
  bool capteurMuet = isnan(temperature) || isnan(humidite);
  if (capteurMuet) {
    snprintf(nouvelle.mesure, sizeof(nouvelle.mesure), "Capteur muet");
  } else if (suivi.resumeIn() > 0) {
    snprintf(nouvelle.mesure, sizeof(nouvelle.mesure), "A : attendre");
  } else {
    snprintf(nouvelle.mesure, sizeof(nouvelle.mesure), "Humidité %d %%", (int)lrintf(humidite));
  }
  if (suivi.resumeIn() > 0) {
    snprintf(nouvelle.etat, sizeof(nouvelle.etat),
             petitEcran() ? "Reprise %lu s" : "Reprise : %lu s", (unsigned long)suivi.resumeIn());
  } else if (suivi.running()) {
    ecrireDuree(nouvelle.etat, sizeof(nouvelle.etat), suivi.timeS());
  } else {
    snprintf(nouvelle.etat, sizeof(nouvelle.etat),
             suivi.timeS() > 0 ? "A : reprendre" : "A : démarrer");
  }
}

// Redessine l'écran, seulement si quelque chose a changé.
void afficher() {
  Page nouvelle = {};
  ecrireTitre(nouvelle.titre, sizeof(nouvelle.titre));
  ecrireDetails(nouvelle);
  if (isnan(temperature)) {
    strcpy(nouvelle.valeur, "--");
  } else {
    formatNumber(temperature, 1, nouvelle.valeur);
  }
  bool pareille = strcmp(nouvelle.titre, page.titre) == 0 &&
                  strcmp(nouvelle.valeur, page.valeur) == 0 &&
                  strcmp(nouvelle.mesure, page.mesure) == 0 &&
                  strcmp(nouvelle.etat, page.etat) == 0;
  if (pareille && !redessiner) {
    return;
  }
  redessiner = false;
  page = nouvelle;
  ecran.clear();
  ecran.title(page.titre);
  ecran.value(page.valeur, isnan(temperature) ? nullptr : "°C");
  ecran.subtitle(page.mesure, page.etat);
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  suivi.begin("CONFORT", "temps_s;reprise;temperature_c;humidite_pct", PERIODE_S);
  retirerEtalonnage();
  lire();
}

void loop() {
  bool aEcrire = suivi.update();
  if (suivi.full()) {
    delay(PAUSE_MS);
    return;  // ne rien dessiner : l'écran garde « Fichier plein »
  }
  if (aEcrire || millis() - lecture >= AFFICHAGE_MS) {
    lire();
  }
  if (aEcrire) {
    enregistrer();
    redessiner = true;  // record() a pu afficher un message
    if (suivi.full()) {
      return;
    }
  }
  afficher();
  delay(PAUSE_MS);
}
