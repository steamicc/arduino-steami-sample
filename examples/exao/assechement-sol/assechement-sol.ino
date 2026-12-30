// ExAO : en combien de temps un sol sèche-t-il, et qu'est-ce qui l'accélère ?
//
// D'après la fiche Automatiser l'arrosage d'une plante du projet The Dexter Lab
// (Wiki@LAB), CC BY-SA 4.0.
//
// Le module Moisture Sensor, planté dans un pot de terre, suit l'humidité du sol pendant
// plusieurs jours. La carte mesure la température et l'humidité de l'air, dont dépend le
// séchage.
//
// 1. Peser le pot rempli de terre sèche, avec la sonde posée dessus (et le paillage, s'il
//    y en a) : c'est la première masse. Arroser avec une quantité d'eau mesurée, puis
//    attendre que l'eau ne s'écoule plus.
// 2. Planter la sonde, sa partie électronique hors de la terre et au sec. Ne plus la
//    bouger ensuite : la mesure dépend de la profondeur et du contact avec la terre.
// 3. Attendre que la température de l'air affichée ne change plus (la carte chauffe),
//    puis appuyer sur A : une ligne tout de suite, puis une toutes les 10 minutes
//    (PERIODE_S). A met en pause, puis reprend ; le temps continue pendant la pause.
//
// Durée du séchage : choisir avant le premier essai ce qui marque la fin, et le garder
// pour tous. Par exemple, le temps que met l'humidité affichée pour passer d'une valeur à
// une autre, ou celui que met le pot pour perdre la moitié de l'eau qu'il contient au
// départ (pesées ci-dessous). Le relevé, lui, s'arrête quand le fichier est plein, que le
// sol soit sec ou non. Si la durée du séchage est inconnue, mettre PERIODE_S à 1800 dès le
// premier essai.
//
// Pour savoir ce qui accélère le séchage, recommencer en ne changeant qu'une chose :
// soleil ou ombre, ventilateur, paillage. Garder le même pot, la même terre, la même
// quantité d'eau et la même profondeur de sonde. Copier le fichier après chaque essai,
// puis l'effacer avant le suivant.
//
// Humidité du sol : le « % » est l'échelle du capteur, de 0 (sec) à 100 (mouillé). Ce n'est
// PAS une quantité d'eau dans la terre : deux terres différentes se comparent par la masse
// d'eau perdue, jamais par le « % ». Pour connaître cette masse, peser le pot :
// 1. peser le pot avec sa sonde, module débranché du câble, juste avant le départ, puis
//    une ou deux fois par jour ; rebrancher, la mesure reprend seule ;
// 2. noter à chaque fois l'heure, la masse et la dernière humidité affichée avant de
//    débrancher ;
// 3. calculer : eau restante = masse du jour - première masse (1 g pour 1 mL), et tracer
//    cette eau en fonction de l'humidité affichée. La courbe ne vaut que pour ce pot, cette
//    terre et cette place de la sonde.
//
// Air : la carte chauffe, et son capteur indique plus que l'air. Le programme retire
// ECART_C : 4,7 °C est un ordre de grandeur mesuré sur V1c, à régler CARTE PAR CARTE. Poser
// un thermomètre à côté, attendre que l'affichage ne change plus, et ajouter à ECART_C la
// différence « affichée moins thermomètre ». Refaire ce réglage en passant de MicroPython à
// Arduino : la carte peut chauffer autrement. C'est la seule correction : l'étalonnage
// gardé par la carte est ignoré, sans être effacé. L'humidité de l'air est recalculée à la
// température corrigée (formule de Magnus). Tant que la carte n'est pas chaude, ces deux
// mesures sont fausses, aussi sur les premières lignes après une coupure de courant. Un
// courant d'air refroidit la carte : ECART_C est alors trop grand, et l'air paraît plus
// froid et plus humide qu'il n'est. Poser la carte hors du courant d'air du ventilateur, à
// la même place pour tous les essais ; si cette place change, refaire le réglage.
//
// Chaque ligne est écrite dans le fichier du disque USB de la carte, SOL.CSV, et sur la
// console série (115200 bauds) :
// temps_s;reprise;humidite_sol_pct;temperature_c;humidite_air_pct. temps_s compte les
// secondes depuis le premier appui sur A, pauses comprises ; reprise vaut 0, puis 1 de plus
// à chaque redémarrage. Noter l'heure du départ. Après une coupure de courant, le relevé
// reprend seul au bout de 30 secondes (A pendant ce temps arrête la reprise), et le temps
// repart de la dernière ligne écrite : la coupure, ces 30 secondes et le temps passé depuis
// cette ligne (jusqu'à une période) ne sont pas comptés. Noter aussi l'heure de la reprise :
// c'est celle de la première ligne où reprise a augmenté.
//
// La puce de la carte ne garde qu'un seul fichier, partagé avec les autres programmes : si
// un autre fichier est là, l'écran le dit (B l'efface, A continue sans fichier). Pour
// repartir d'un fichier vide, tenir le bouton B pendant le démarrage jusqu'au message
// « Effacement ». Le fichier est limité à 16 000 octets, soit trois jours et demi au moins,
// ou une dizaine de jours avec PERIODE_S à 1800 (30 minutes). Quand il est plein, l'écran
// affiche « Fichier plein » et le relevé s'arrête.
//
// Pour copier le fichier : appuyer sur A (pause), attendre que l'écran n'indique plus de
// ligne en attente, puis débrancher le câble USB, et aussi la batterie si elle est
// branchée, et rebrancher à l'ordinateur (le bouton Reset ne suffit pas). Le fichier est
// sur le lecteur STEAMI. Appuyer sur A pendant les 30 secondes pour que le relevé ne
// reprenne pas.
//
// L'écran signale : « Capteur absent », ou « Sonde absente » sur V1a et V1b (module
// débranché : « -- », case vide dans le fichier, et la mesure reprend seule au
// rebranchement), « Air : -- » (capteur de la carte muet ; si c'est dès le démarrage,
// redémarrer la carte), « 2 en attente » (lignes refusées par le disque, que le programme
// essaie de nouveau d'écrire), « 1 perdue » (ligne qui ne sera jamais écrite), « Sans
// fichier » (mesures sur la console seulement, jusqu'au redémarrage).
//
// Matériel : le module Moisture Sensor du Climate Action Kit de Forward Education, branché
// directement à la carte par un câble Jacdac (NE PAS BRANCHER LA BREAKOUT BOARD DE CE KIT
// SUR LA CARTE), un pot de terre et une balance. Poser la carte à l'écart de l'eau, du
// soleil et du ventilateur, plus haut que le pot, et l'alimenter par un chargeur USB. Toutes
// les révisions de la carte conviennent.
//
// Essayé sur une V1c sans le module Moisture Sensor ; pas encore avec lui, ni avec une
// vraie coupure de courant.
//
// Fichiers à garder ensemble : releve.h, releve.cpp, suivi.h et suivi.cpp doivent rester
// dans le dossier du croquis, à côté de assechement-sol.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/assechement-sol de micropython-steami-sample. Le
// fichier d'un langage se continue dans l'autre.

#include <SteamiBoard.h>
#include <SteamiButtons.h>
#include <SteamiHumidity.h>
#include <SteamiJacdac.h>
#include <SteamiScreen.h>
#include <SteamiTemperature.h>

#include "suivi.h"

const uint32_t PERIODE_S = 600;  // une ligne écrite toutes les 10 minutes
// Ce que la carte indique de plus que l'air, en °C : à régler carte par carte avec un
// thermomètre.
const float ECART_C = 4.7;
const uint32_t AFFICHAGE_MS = 2000;
// Un module qui redémarre garde sa dernière mesure pendant ce temps.
const uint32_t GARDE_MS = 5000;
const uint32_t PAUSE_MS = 20;

SteamiScreen ecran;
SteamiButtons boutons;
JacdacMoistureSensor sonde;
SteamiTemperature thermometre;
SteamiHumidity hygrometre;
LongRecorder suivi(ecran, boutons);

float sol = NAN;          // dernière humidité du sol, en %...
uint32_t solMs = 0;       // ... et son instant
bool nul = false;         // la dernière réponse du module était 0
float temperature = NAN;  // de l'air, en °C
float humidite = NAN;     // de l'air, en %
uint32_t lecture = 0;     // heure de la dernière lecture

struct Page {
  char titre[24];
  char valeur[16];
  char detail[32];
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

// Met à jour sol ; NAN quand le module ne répond plus depuis GARDE_MS.
void lireSol() {
  float mesure = sonde.moisture();
  bool dejaNul = nul;
  nul = mesure == 0;
  if (nul && !dejaNul) {
    mesure = NAN;  // un module qui se réveille peut répondre 0 : attendre la suivante
  }
  if (!isnan(mesure)) {
    sol = mesure;
    solMs = millis();
  } else if (millis() - solMs > GARDE_MS) {
    sol = NAN;
  }
}

// Lit l'humidité du sol, la température et l'humidité de l'air ; NAN pour ce qui ne répond
// pas.
void lire() {
  lireSol();
  float lueC = thermometre.read();
  temperature = lueC - ECART_C;
  humidite = humiditeCorrigee(hygrometre.read(), lueC, temperature);
  lecture = millis();
}

void enregistrer() {
  char texteSol[16];
  char texteTemperature[16];
  char texteHumidite[16];
  char ligne[50];
  formatNumber(sol, 1, texteSol);
  formatNumber(temperature, 1, texteTemperature);
  formatNumber(humidite, 1, texteHumidite);
  snprintf(ligne, sizeof(ligne), "%s;%s;%s", texteSol, texteTemperature, texteHumidite);
  suivi.record(ligne);  // « nan » donne une case vide
}

void ecrireDuree(char* texte, size_t taille, unsigned long secondes) {
  unsigned long minutes = secondes / 60;
  if (minutes < 60) {
    snprintf(texte, taille, "%lu min", minutes);
  } else {
    snprintf(texte, taille, "%lu h %02lu min", minutes / 60, minutes % 60);
  }
}

// L'écran de 128 px (V1a, V1b) coupe un titre, ou une dernière ligne, de 14 caractères.
bool petitEcran() { return ecran.width() < 200; }

// Le titre signale ce qui empêche d'écrire, ou le module absent.
void ecrireTitre(char* texte, size_t taille) {
  unsigned long perdues = suivi.lost();
  if (!suivi.ready()) {
    snprintf(texte, taille, "Sans fichier");
  } else if (suivi.waiting() > 0) {
    snprintf(texte, taille, "%d en attente", suivi.waiting());
  } else if (perdues > 0) {
    snprintf(texte, taille, "%lu perdue%s", perdues, perdues > 1 ? "s" : "");
  } else if (isnan(sol)) {
    snprintf(texte, taille, petitEcran() ? "Sonde absente" : "Capteur absent");
  } else {
    snprintf(texte, taille, "Humidité sol");
  }
}

// Les deux lignes du bas (14 caractères au plus, 13 sur la dernière).
void ecrireDetails(Page& nouvelle) {
  if (suivi.resumeIn() > 0) {
    char reprise[24];
    snprintf(reprise, sizeof(reprise), "Reprise : %lu s", (unsigned long)suivi.resumeIn());
    strcpy(nouvelle.detail, petitEcran() ? reprise : "A : attendre");
    strcpy(nouvelle.etat, petitEcran() ? "A : attendre" : reprise);
    return;
  }
  if (isnan(temperature)) {
    snprintf(nouvelle.detail, sizeof(nouvelle.detail), "Air : --");
  } else {
    char degres[16];
    formatNumber(temperature, 1, degres);
    snprintf(nouvelle.detail, sizeof(nouvelle.detail), "Air : %s °C", degres);
  }
  if (suivi.running()) {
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
  if (isnan(sol)) {
    strcpy(nouvelle.valeur, "--");
  } else {
    formatNumber(sol, 1, nouvelle.valeur);
  }
  bool pareille = strcmp(nouvelle.titre, page.titre) == 0 &&
                  strcmp(nouvelle.valeur, page.valeur) == 0 &&
                  strcmp(nouvelle.detail, page.detail) == 0 &&
                  strcmp(nouvelle.etat, page.etat) == 0;
  if (pareille && !redessiner) {
    return;
  }
  redessiner = false;
  page = nouvelle;
  ecran.clear();
  ecran.title(page.titre);
  ecran.value(page.valeur, isnan(sol) ? nullptr : "%");
  ecran.subtitle(page.detail, page.etat);
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  suivi.begin("SOL", "temps_s;reprise;humidite_sol_pct;temperature_c;humidite_air_pct", PERIODE_S);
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
