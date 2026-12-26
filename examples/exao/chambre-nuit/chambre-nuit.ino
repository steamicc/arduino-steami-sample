// ExAO : suivre la lumière, le bruit, la température et l'humidité d'une chambre
// pendant la nuit.
//
// D'après la fiche Étudier la lumière et le sommeil du projet SteamCity (Wiki@LAB),
// CC BY-SA 4.0.
//
// « Que se passe-t-il dans une chambre pendant la nuit ? » Toutes les 2 minutes, le
// programme écrit une ligne : la lumière moyenne, le niveau sonore moyen, la seconde
// la plus forte, la température et l'humidité de l'air. AUCUN SON N'EST ENREGISTRÉ,
// seulement ces nombres. Demander l'autorisation des parents avant le relevé, et le
// présenter à toutes les personnes qui dorment dans la chambre.
//
// Tenir aussi un journal de sommeil sur papier : heure du départ, du coucher, de
// l'extinction de la lampe, des réveils et du lever. C'est lui qui donne un sens aux
// courbes : la carte mesure la chambre, pas le sommeil.
//
// Installation : poser la carte sur un meuble, HORS DU LIT, avec un chargeur USB lui
// aussi hors du lit, sans rien poser dessus. Même quand la page est noire, l'écran de
// la V1c reste un peu éclairé, et une LED bleue s'allume à chaque écriture : placer un
// carton debout devant la carte, sans l'enfermer (elle chaufferait davantage). Écarter
// le module de l'écran et de la LED, face à la pièce.
//
// Allumer la carte une dizaine de minutes avant le départ : tant qu'elle n'est pas
// chaude, la température est trop basse et l'humidité trop haute. Appuyer sur A pour
// démarrer. 30 SECONDES PLUS TARD, LA PAGE DEVIENT NOIRE et le relevé continue. Un
// appui sur A ou sur B la rallume pour 30 secondes, sans rien changer au relevé. Page
// allumée, A met en pause, puis reprend ; B garde seulement la page allumée 30 secondes
// de plus. Pour mettre en pause pendant la nuit, il faut donc deux appuis sur A.
// Pendant une pause, la page reste allumée. La période interrompue par une pause n'est
// pas enregistrée, et la reprise commence une période entière.
//
// L'écran montre la lumière, en pourcentage (jusqu'à 0,0015 %, la plus petite valeur du
// module ; 0 : rien de mesuré), le niveau sonore de la dernière seconde, la température
// et la durée. Il signale : « pas de module » (Light Sensor absent ou débranché),
// « Micro muet », « Capteur muet » (température ou humidité), « Son, T° muets » (les
// deux à la fois), « 2 en attente » (lignes que le disque refuse, nouvel essai plus
// tard), « 1 perdue » et « Non enregistré » (pas de disque, ou choix « sans fichier » :
// mesures sur la console seulement). Une mesure qui manque laisse sa case vide, les
// autres continuent, et le module, une fois rebranché, est repris tout seul. UNE PANNE
// NE RALLUME PAS LA PAGE : vérifier l'écran pendant les 30 premières secondes, puis le
// matin avec un appui.
//
// Fichier du disque USB, CHAMBRE.CSV :
// temps_s;reprise;lumiere_pct;niveau_db;max_db;temperature_c;humidite_pct. temps_s
// compte les secondes depuis le départ, pauses comprises. Chaque départ écrit aussitôt
// une ligne sans niveau sonore. lumiere_pct est la moyenne d'une lecture toutes les
// 5 secondes : une lampe allumée peu de temps donne une petite valeur. niveau_db est la
// moyenne de l'énergie du son, vide quand moins de la moitié de la période a été
// mesurée.
//
// Après une coupure de courant, le relevé continue seul au bout de 30 secondes, et
// reprise augmente de 1. L'écran s'éclaire alors pendant une à deux minutes. La durée de
// la coupure n'est pas comptée : noter l'heure de la reprise. A pendant ces 30 secondes
// arrête la reprise. La carte a pu refroidir : dans l'exploitation, écarter les cinq
// premières lignes de chaque reprise (une dizaine de minutes), où la température est
// trop basse et l'humidité trop haute. Si le fichier est plein, ou si le disque ne
// répond pas au redémarrage, le relevé ne reprend pas et L'ÉCRAN RESTE ALLUMÉ jusqu'à
// ce qu'on intervienne.
//
// Durée : le fichier est limité à 16 000 octets, soit au moins 14 heures. Une nuit,
// donc : copier le fichier chaque matin, puis tenir B pendant le démarrage, jusqu'au
// message « Effacement », pour repartir d'un fichier vide. Fichier plein, le relevé
// s'arrête, et la page le dit au premier appui.
//
// Pour lire le fichier : appuyer sur A jusqu'à lire « A : reprendre » (inutile si la
// page dit « Fichier plein »), attendre qu'il n'y ait plus de ligne en attente,
// débrancher le câble USB, et aussi la batterie si elle est branchée, puis rebrancher à
// l'ordinateur (le bouton Reset ne suffit pas). Le fichier est sur le lecteur STEAMI.
// Appuyer sur A pendant le décompte pour que rien ne s'ajoute. La puce de la carte ne
// garde qu'un seul fichier, partagé avec les autres programmes : si un autre fichier
// est là, l'écran le dit (B l'efface, A continue sans fichier).
//
// Exactitude. Lumière : une fraction de la plus grande valeur du module, ni des lux ni
// une énergie ; elle sert à comparer des moments d'une même nuit, module immobile.
// Son : des dB estimés, sans étalonnage, à ne pas comparer à un seuil réglementaire ;
// le son qui arrive pendant l'écriture d'une ligne n'est compté qu'en partie.
// Température : la carte chauffe, le programme retire ECART_C. 4,7 °C est un ordre de
// grandeur mesuré sur V1c : le régler carte par carte avec un thermomètre posé à côté,
// carton en place, en ajoutant à ECART_C la différence (température affichée moins
// celle du thermomètre). Refaire ce réglage en passant de MicroPython à Arduino : la
// carte peut chauffer autrement. L'humidité est recalculée à la température de l'air
// (formule de Magnus) et dépend donc aussi de ce réglage.
//
// Matériel : la carte (microphone, capteurs de température et d'humidité, écran, boutons
// A et B, disque USB), toutes révisions, et le module Light Sensor du kit Jacdac A de
// KittenBot, branché sur le connecteur Jacdac.
//
// Croquis pas encore essayé sur une carte.
//
// Fichiers à garder ensemble : releve.h, releve.cpp, suivi.h et suivi.cpp doivent rester
// dans le dossier du croquis, à côté de chambre-nuit.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/chambre-nuit de micropython-steami-sample. Le
// fichier d'un langage se continue dans l'autre.

#include <SteamiBoard.h>
#include <SteamiButtons.h>
#include <SteamiHumidity.h>
#include <SteamiJacdac.h>
#include <SteamiMicrophone.h>
#include <SteamiScreen.h>
#include <SteamiTemperature.h>

#include "suivi.h"

const uint32_t PERIODE_S = 120;  // une ligne toutes les 2 minutes
// Ce que la carte indique de plus que l'air, en °C : à régler carte par carte avec un
// thermomètre.
const float ECART_C = 4.7;
const uint32_t ALLUMAGE_MS = 30000;  // la page devient noire après ce temps
const uint32_t FENETRE_MS = 1000;    // un niveau sonore par seconde
const uint32_t MUET_MS = 5000;       // sans niveau depuis ce temps : micro muet, nouvel essai
const uint32_t LECTURE_MS = 5000;    // lumière, température et humidité
const uint32_t PAUSE_MS = 20;

SteamiScreen ecran;
SteamiButtons boutons;
SteamiMicrophone micro;
JacdacLightSensor capteur;
SteamiTemperature thermometre;
SteamiHumidity hygrometre;
LongRecorder suivi(ecran, boutons);

bool muet = false;
float niveau = NAN;     // de la dernière seconde
float energie = 0;      // somme des énergies de la période
uint32_t fenetres = 0;  // nombre de secondes mesurées dans la période
float lePlusFort = NAN;
uint32_t entendu = 0;  // dernier niveau reçu, ou dernier essai

float lumiere = NAN;      // dernière lecture, en %
float temperature = NAN;  // de l'air, en °C
float humidite = NAN;     // de l'air, en %
float sommeLumiere = 0;
uint32_t lectures = 0;  // nombre de lectures du module dans la période
uint32_t lecture = 0;   // heure de la dernière lecture

bool parti = false;  // le relevé a déjà démarré
bool enMarche = false;
bool veille = false;  // page noire : rien ne la rallume, ni une panne, ni un message de suivi
uint32_t allume = 0;  // départ, ou dernier appui

struct Page {
  char titre[24];
  char valeur[16];
  const char* unite;
  char mesures[32];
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

// Lit la lumière, la température et l'humidité ; NAN pour ce qui ne répond pas.
void lire() {
  lecture = millis();
  lumiere = capteur.lightLevel();
  if (!isnan(lumiere)) {
    sommeLumiere += lumiere;
    lectures++;
  }
  float lueC = thermometre.read();
  temperature = lueC - ECART_C;
  humidite = humiditeCorrigee(hygrometre.read(), lueC, temperature);
}

// Ajoute le niveau de la dernière seconde, s'il est prêt ; relance un micro muet.
void ecouter() {
  if (micro.levelReady()) {
    entendu = millis();
    float db = micro.read();
    if (isnan(db)) {
      return;
    }
    niveau = db;
    muet = false;
    energie += powf(10, db / 10);
    fenetres++;
    if (!(lePlusFort >= db)) {  // vrai aussi quand le maximum est encore NAN
      lePlusFort = db;
    }
  } else if (millis() - entendu >= MUET_MS) {
    muet = true;
    micro.begin();
    micro.read();  // relance un micro qui s'est arrêté ; ce niveau n'est pas compté
    entendu = millis();
  }
}

void nouvellePeriode() {
  energie = 0;
  fenetres = 0;
  lePlusFort = NAN;
  sommeLumiere = 0;
  lectures = 0;
}

// Écrit une ligne, une case vide par mesure qui manque, et commence une période.
void ecrire() {
  float son = NAN;
  float fort = NAN;
  if (fenetres > 0 && 2 * fenetres * FENETRE_MS >= PERIODE_S * 1000) {  // au moins la moitié
    son = 10 * log10f(energie / fenetres);
    fort = lePlusFort;
  }
  char texteLumiere[16];
  char texteSon[16];
  char texteFort[16];
  char texteTemperature[16];
  char texteHumidite[16];
  char ligne[80];
  formatNumber(lectures > 0 ? sommeLumiere / lectures : NAN, 4, texteLumiere);
  formatNumber(son, 1, texteSon);
  formatNumber(fort, 1, texteFort);
  formatNumber(temperature, 1, texteTemperature);
  formatNumber(humidite, 1, texteHumidite);
  snprintf(ligne, sizeof(ligne), "%s;%s;%s;%s;%s", texteLumiere, texteSon, texteFort,
           texteTemperature, texteHumidite);
  suivi.record(ligne);
  nouvellePeriode();
}

// Une ligne sans niveau sonore, puis une période entière, sans rien d'avant.
void ecrireDepart() {
  suivi.restartPeriod();
  nouvellePeriode();
  lire();
  ecrire();
  micro.setWindow(FENETRE_MS);  // jette la seconde commencée avant
  micro.read();                 // et celle déjà finie
  nouvellePeriode();
}

// L'écran de 128 px (V1a, V1b) coupe un titre ou une dernière ligne de plus de 13 caractères.
bool petitEcran() { return ecran.width() < 200; }

// Le titre signale ce qui empêche d'écrire.
void ecrireTitre(char* texte, size_t taille) {
  unsigned long perdues = suivi.lost();
  if (!suivi.ready()) {
    snprintf(texte, taille, petitEcran() ? "Sans fichier" : "Non enregistré");
  } else if (suivi.waiting() > 0) {
    snprintf(texte, taille, "%d en attente", suivi.waiting());
  } else if (perdues > 0) {
    snprintf(texte, taille, "%lu perdue%s", perdues, perdues > 1 ? "s" : "");
  } else {
    snprintf(texte, taille, "Chambre");
  }
}

// Quatre décimales sous 1 % : 0,0015 % ne doit pas se lire 0.
void ecrireLumiere(char* texte) {
  if (isnan(lumiere)) {
    strcpy(texte, "--");
  } else if (lumiere == 0) {
    strcpy(texte, "0");
  } else {
    formatNumber(lumiere, lumiere < 1 ? 4 : 1, texte);
  }
}

void ecrireMesures(char* texte, size_t taille) {
  bool capteurMuet = isnan(temperature) || isnan(humidite);
  if (muet) {
    snprintf(texte, taille, capteurMuet ? "Son, T° muets" : "Micro muet");
  } else if (capteurMuet) {
    snprintf(texte, taille, "Capteur muet");
  } else {
    char son[8] = "--";
    char degres[16];
    if (!isnan(niveau)) {
      snprintf(son, sizeof(son), "%d", (int)lrintf(niveau));
    }
    formatNumber(temperature, 1, degres);
    snprintf(texte, taille, "%s dB %s °C", son, degres);
  }
}

void ecrireEtat(char* texte, size_t taille) {
  unsigned long minutes = suivi.timeS() / 60;
  if (suivi.resumeIn() > 0) {
    snprintf(texte, taille, petitEcran() ? "Reprise %lu s" : "Reprise : %lu s",
             (unsigned long)suivi.resumeIn());
  } else if (!suivi.running()) {
    snprintf(texte, taille, suivi.timeS() > 0 ? "A : reprendre" : "A : démarrer");
  } else if (minutes < 60) {
    snprintf(texte, taille, "%lu min", minutes);
  } else {
    snprintf(texte, taille, "%lu h %02lu min", minutes / 60, minutes % 60);
  }
}

// Redessine l'écran, seulement si quelque chose a changé.
void afficher() {
  Page nouvelle = {};
  ecrireTitre(nouvelle.titre, sizeof(nouvelle.titre));
  ecrireLumiere(nouvelle.valeur);
  nouvelle.unite = isnan(lumiere) ? "pas de module" : "%";
  ecrireMesures(nouvelle.mesures, sizeof(nouvelle.mesures));
  ecrireEtat(nouvelle.etat, sizeof(nouvelle.etat));
  // L'unité change toujours avec la valeur.
  bool pareille = strcmp(nouvelle.titre, page.titre) == 0 &&
                  strcmp(nouvelle.valeur, page.valeur) == 0 &&
                  strcmp(nouvelle.mesures, page.mesures) == 0 &&
                  strcmp(nouvelle.etat, page.etat) == 0;
  if (pareille && !redessiner) {
    return;
  }
  redessiner = false;
  page = nouvelle;
  ecran.clear();
  ecran.title(page.titre);
  ecran.value(page.valeur, page.unite);
  ecran.subtitle(page.mesures, page.etat);
  ecran.show();
}

void eteindre() {
  ecran.clear();
  ecran.show();
  veille = true;
  suivi.setDark(true);
}

void rallumer() {
  if (veille) {
    veille = false;
    suivi.setDark(false);
    redessiner = true;
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  micro.setWindow(FENETRE_MS);
  muet = !micro.begin();
  capteur.lightLevel();  // cherche le module (0,6 s)
  entendu = millis();
  suivi.begin("CHAMBRE", "temps_s;reprise;lumiere_pct;niveau_db;max_db;temperature_c;humidite_pct",
              PERIODE_S);
  allume = millis();
  retirerEtalonnage();
  lire();
}

void loop() {
  // Page noire ou fichier plein : A rallume seulement. Il n'est lu qu'une fois par tour,
  // ici : une seconde lecture dans suivi.update() prendrait parfois l'appui pour une pause.
  bool pause = boutons.wasPressed(SteamiButton::A);
  bool appui = boutons.wasPressed(SteamiButton::B);
  if (veille || suivi.full()) {
    appui = pause || appui;
    pause = false;
  }
  if (appui) {
    allume = millis();
    rallumer();
  }
  bool aEcrire = suivi.update(pause);

  if (!suivi.full()) {
    ecouter();
    if (millis() - lecture >= LECTURE_MS) {
      lire();
    }
    bool depart = suivi.running() && !enMarche;
    enMarche = suivi.running();
    if (depart) {
      parti = true;
      allume = millis();
      ecrireDepart();
    } else if (aEcrire) {
      ecrire();
    }
    if (depart || aEcrire) {
      redessiner = true;  // record() a pu afficher un message
    }
  }

  if (!parti || !(suivi.running() || suivi.full())) {  // avant le départ, ou en pause
    allume = millis();
    rallumer();
  } else if (!veille && millis() - allume >= ALLUMAGE_MS) {
    eteindre();
  }
  if (!suivi.full() && !veille) {  // plein : l'écran garde « Fichier plein »
    afficher();
  }
  delay(PAUSE_MS);
}
