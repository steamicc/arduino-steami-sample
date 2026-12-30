// ExAO : mesurer la vitesse de rotation d'une éolienne ou d'un anémomètre, en tours par
// minute.
//
// D'après la fiche Construire une station météo complète et la fiche Construire une
// machine éolienne à 50 g du projet The Dexter Lab (Wiki@LAB), CC BY-SA 4.0.
//
// Un aimant est fixé à la partie qui tourne ; le module Magnet Sensor, immobile, est posé
// là où l'aimant passe une fois par tour. A démarre la mesure, puis la met en pause et la
// reprend. Toutes les 5 secondes, l'écran donne la vitesse de rotation en tours par
// minute. Comparer par exemple plusieurs vitesses d'un ventilateur, ou plusieurs formes
// de pales.
//
// Le calcul : la durée entre le dernier passage des 5 secondes précédentes et le dernier
// de celles-ci, divisée par le nombre de tours faits entre les deux. C'est plus fin que
// de compter les tours en 5 secondes, où un tour de plus ou de moins change le résultat
// de 12 tours par minute. Sans passage précédent utilisable (premier relevé, ou aimant
// passé pendant l'écriture du fichier), le calcul part du premier passage des
// 5 secondes.
//
// Aucun passage en 5 secondes : la vitesse affichée est 0. Un seul passage, sans passage
// précédent utilisable : « Trop lent », rien n'est écrit. En dessous de 12 tours par
// minute, l'aimant peut ne pas passer à chaque relevé : augmenter FENETRE_S. Si le module
// est débranché, l'écran indique « Capteur absent », rien n'est écrit, et la mesure
// reprend seule au rebranchement. Un débranchement de moins de 2 secondes environ n'est
// pas vu et peut donner un relevé trop bas : refaire la série.
//
// Chaque relevé est écrit dans le fichier du disque USB de la carte, EOLIENNE.CSV, et sur
// la console série (115200 bauds) : temps_s;tours_min. Le temps part du premier appui sur
// A et compte aussi les pauses. La puce de la carte ne garde qu'un seul fichier, partagé
// avec les autres programmes : si un autre fichier est là, l'écran le dit (B l'efface, A
// continue sans fichier). Les nouveaux relevés s'ajoutent à la suite, même après un
// redémarrage (une ligne vide sépare deux démarrages, et le temps repart de zéro) ; pour
// repartir d'un fichier vide, tenir le bouton B pendant le démarrage jusqu'au message
// « Effacement ». Le fichier est limité à 16 000 octets, de l'ordre de 1 600 relevés,
// soit un peu plus de 2 heures de mesure ; ensuite, l'écran indique « fichier plein ».
// Pour voir le fichier sur le lecteur STEAMI, débrancher le câble USB, et aussi la
// batterie si elle est branchée, puis rebrancher (le bouton Reset ne suffit pas). Sans
// fichier (pas de disque, écriture refusée, ou choix « sans fichier »), l'écran indique
// « sans fichier ». Dans les deux cas, les mesures continuent, visibles sur la console.
//
// Ce que le programme suppose : un seul aimant, que le module signale une fois par tour.
// Avec plusieurs aimants, les répartir régulièrement et changer AIMANTS_PAR_TOUR. La
// vitesse la plus grande que le module peut suivre et l'exactitude de la mesure restent à
// vérifier : une vitesse qui baisse d'un coup quand le vent augmente vient sans doute de
// passages manqués. Bien fixer l'aimant : il ne doit pas pouvoir se détacher pendant la
// rotation.
//
// Matériel : la carte, le module Magnet Sensor du kit Jacdac A de KittenBot, branché sur
// le connecteur Jacdac de la carte, un aimant, et une éolienne ou un anémomètre.
//
// Fichiers à garder ensemble : releve.h et releve.cpp doivent rester dans le dossier du
// croquis, à côté de eolienne-tours.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/eolienne-tours de micropython-steami-sample. Le
// fichier d'un langage se continue dans l'autre.

#include <SteamiButtons.h>
#include <SteamiJacdac.h>
#include <SteamiScreen.h>

#include "releve.h"

const uint32_t FENETRE_S = 5;  // durée d'un relevé
const int AIMANTS_PAR_TOUR = 1;
const uint32_t PAUSE_MS = 2;

SteamiScreen ecran;
SteamiButtons boutons;
JacdacMagnetSensor capteur;
Recorder releve(ecran, boutons);

bool parti = false;  // A a déjà été appuyé
uint32_t depart = 0;
char vitesseTexte[16] = "--";  // la dernière valeur affichée

// La vitesse d'après les passages d'un relevé (instants en ms). precedent est le dernier
// passage du relevé d'avant, s'il est connu (avecPrecedent). Rend 0 sans passage, et NAN
// si un passage seul ne permet pas de calculer une durée.
float toursParMinute(int passages, uint32_t premier, uint32_t dernier, bool avecPrecedent,
                     uint32_t precedent) {
  if (passages == 0) {
    return 0;
  }
  if (!avecPrecedent) {
    precedent = premier;
    passages--;
  }
  uint32_t duree = dernier - precedent;
  if (passages == 0 || duree == 0) {
    return NAN;
  }
  return 60000.0f * passages / (duree * AIMANTS_PAR_TOUR);
}

// Une page de l'écran (14 caractères au plus par ligne, 13 sur la dernière).
void afficher(const char* valeur, const char* detail, const char* action) {
  ecran.clear();
  ecran.title("Éolienne");
  ecran.value(valeur, strcmp(valeur, "--") == 0 ? nullptr : "tours/min");
  ecran.subtitle(detail, action);
  ecran.show();
}

// Attend le module Jacdac ; rend faux si A met en pause.
bool attendreCapteur() {
  afficher("--", "Capteur absent", "A : pause");
  while (!capteur.isConnected()) {
    if (boutons.wasPressed(SteamiButton::A)) {
      return false;
    }
    delay(PAUSE_MS * 10);
  }
  afficher("--", "mesure...", "A : pause");
  return true;
}

// Écrit et affiche un relevé.
void noter(float vitesse) {
  if (isnan(vitesse)) {
    strcpy(vitesseTexte, "--");
    afficher(vitesseTexte, "Trop lent", "A : pause");
    return;
  }
  char ligne[40];
  char duree[16];
  unsigned long temps = (millis() - depart + 500) / 1000;
  formatNumber(vitesse, 1, vitesseTexte);
  snprintf(ligne, sizeof(ligne), "%lu;%s", temps, vitesseTexte);
  snprintf(duree, sizeof(duree), "%lu s", temps);
  const char* detail = duree;
  if (!releve.record(ligne)) {
    detail = releve.full() ? "fichier plein" : "sans fichier";
  }
  afficher(vitesseTexte, detail, "A : pause");
}

// Relevés à la suite, jusqu'à l'appui sur A.
void mesurer() {
  strcpy(vitesseTexte, "--");
  afficher(vitesseTexte, "mesure...", "A : pause");
  bool avecPrecedent = false;
  uint32_t precedent = 0;
  bool manque = false;  // un passage a eu lieu pendant l'écriture, à un instant inconnu
  int passages = 0;
  uint32_t premier = 0;
  uint32_t dernier = 0;
  capteur.wasDetected();  // oublie un passage d'avant l'appui sur A
  uint32_t debut = millis();
  while (!boutons.wasPressed(SteamiButton::A)) {
    if (!capteur.isConnected()) {
      strcpy(vitesseTexte, "--");
      if (!attendreCapteur()) {
        return;
      }
      capteur.wasDetected();
      avecPrecedent = false;
      manque = false;
      passages = 0;
      debut = millis();
    } else if (capteur.wasDetected()) {
      dernier = millis();
      if (passages == 0) {
        premier = dernier;
      }
      passages++;
    }
    if (millis() - debut >= FENETRE_S * 1000) {
      if (manque && passages == 0) {
        noter(NAN);
      } else {
        noter(toursParMinute(passages, premier, dernier, avecPrecedent, precedent));
      }
      // L'écriture et l'affichage prennent du temps : un aimant passé pendant ce temps
      // est signalé, mais ni son instant ni le nombre de passages ne sont connus.
      manque = capteur.wasDetected();
      avecPrecedent = passages > 0 && !manque;
      precedent = dernier;
      passages = 0;
      debut += FENETRE_S * 1000;
      if (millis() - debut >= FENETRE_S * 1000) {
        debut = millis();
      }
    }
    delay(PAUSE_MS);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  releve.begin("EOLIENNE", "temps_s;tours_min");
  capteur.isConnected();  // cherche le module (0,6 s) avant le premier appui sur A
  boutons.wasPressed(SteamiButton::A);
  afficher("--", "tours par min", "A : démarrer");
}

void loop() {
  if (boutons.wasPressed(SteamiButton::A)) {
    if (!parti) {
      parti = true;
      depart = millis();
    }
    mesurer();
    afficher(vitesseTexte, "en pause", "A : reprendre");
  }
  delay(PAUSE_MS * 10);
}
