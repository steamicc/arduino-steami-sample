// ExAO : relever le temps qu'il fait pendant plusieurs jours. La pression annonce-t-elle
// la pluie ?
//
// D'après la fiche Construire une station météo complète du projet The Dexter Lab
// (Wiki@LAB), CC BY-SA 4.0, et la fiche Végétaliser la ville du projet SteamCity
// (Wiki@LAB), CC BY-SA 4.0.
//
// La carte mesure la pression de l'air. Le module Env Sensor, placé dehors au bout de son
// câble, mesure la température et l'humidité. Deux modules facultatifs complètent la
// station : un Magnet Sensor devant l'aimant d'un anémomètre (vent, en tours par minute)
// et un Light Sensor (lumière, en pourcentage).
//
// Au démarrage, l'écran montre la température ; gauche et droite sur la croix changent la
// grandeur montrée. A démarre le relevé : une ligne tout de suite, puis une toutes les
// 10 minutes (PERIODE_S). Un nouvel appui sur A met le relevé en pause, un autre le
// reprend ; le temps continue pendant la pause. Noter chaque jour le temps qu'il fait,
// avec l'heure, pour le comparer ensuite à la courbe de pression.
//
// Autre usage, choisir un lieu à végétaliser : relever plusieurs lieux les mêmes jours,
// avec une carte par lieu, puis comparer leur température, leur humidité et leur lumière.
//
// Pression : c'est celle du lieu, NON RAMENÉE AU NIVEAU DE LA MER. Elle est donc plus
// basse que celle des bulletins météo (d'environ 1 hPa tous les 8 m d'altitude). Ce sont
// ses variations qu'il faut suivre.
//
// Vent : le fichier reçoit la moyenne sur toute la période, et non la vitesse à l'instant
// de la mesure. Après une pause, la moyenne part de la reprise. La case est vide sur la
// première ligne d'un relevé et si le vent a été mesuré pendant moins de la moitié de la
// période (pause, module absent). L'écran montre la vitesse des 10 dernières secondes
// (VENT_S), par pas de 6 tours par minute. Ce ne sont pas des km/h : il faudrait étalonner
// l'anémomètre. Avec plusieurs aimants, changer AIMANTS_PAR_TOUR. La plus grande vitesse
// que le module peut suivre reste à vérifier.
//
// Lumière : une fraction de la plus grande valeur que le module sait donner, et non des
// lux. Sous 10 %, elle a quatre décimales : le module compte par pas de 0,0015 %.
//
// Chaque ligne est écrite dans le fichier du disque USB de la carte, METEO.CSV, et sur la
// console série (115200 bauds) :
// temps_s;reprise;temperature_c;humidite_pct;pression_hpa;vent_tr_min;lumiere_pct.
// temps_s compte les secondes depuis le premier appui sur A, pauses comprises ; reprise
// vaut 0, puis 1 de plus à chaque redémarrage. Noter l'heure du départ. Après une coupure
// de courant, le relevé reprend seul au bout de 30 secondes, et la durée de la coupure
// n'est pas comptée : noter aussi l'heure de la reprise. A pendant ces 30 secondes arrête
// la reprise.
//
// La puce de la carte ne garde qu'un seul fichier, partagé avec les autres programmes : si
// un autre fichier est là, l'écran le dit (B l'efface, A continue sans fichier). Pour
// repartir d'un fichier vide, tenir le bouton B pendant le démarrage jusqu'au message
// « Effacement ». Le fichier est limité à 16 000 octets, soit deux jours et demi au moins.
// Pour une semaine, mettre PERIODE_S à 1800 (30 minutes). Quand il est plein, l'écran
// affiche « Fichier plein » et le relevé s'arrête.
//
// Pour copier le fichier : appuyer sur A (pause), attendre que l'écran n'indique plus de
// ligne en attente, puis débrancher le câble USB, et aussi la batterie si elle est
// branchée, et rebrancher à l'ordinateur (le bouton Reset ne suffit pas). Le fichier est
// sur le lecteur STEAMI. Appuyer sur A pendant les 30 secondes pour que le relevé ne
// reprenne pas.
//
// Module débranché : l'écran montre « -- », la case reste vide dans le fichier, et la
// mesure reprend seule au rebranchement. L'écran signale aussi : « Capteur absent » (l'Env
// Sensor), « Sans pression » (si le message est là dès le démarrage, redémarrer la carte),
// « 2 en attente » (lignes refusées par le disque, que le programme essaie de nouveau
// d'écrire), « 1 perdue » (ligne qui ne sera jamais écrite), « Sans fichier » (mesures sur
// la console seulement, jusqu'au redémarrage). Sur l'écran plus petit des V1a et V1b,
// « Capteur absent » devient « Sans capteur ».
//
// Matériel : la carte (toutes les révisions) et le module Env Sensor du kit Jacdac B de
// KittenBot ; facultatifs, les modules Magnet Sensor (avec un aimant et un anémomètre) et
// Light Sensor du kit A. Garder la carte et les modules à l'abri de la pluie, et l'Env
// Sensor à l'ombre et loin de la carte, qui chauffe. Alimenter la carte par un chargeur
// USB : le programme démarre avec elle.
//
// Bibliothèque STeaMi 0.85.5 ou plus récente : avec une version plus ancienne, un vrai
// module Env Sensor ne donne aucune mesure, et l'écran garde « -- ».
//
// Essayé sur une V1c, et avec un vrai Env Sensor sur une V1b ; pas encore avec un
// anémomètre, ni avec une vraie coupure de courant.
//
// Fichiers à garder ensemble : releve.h, releve.cpp, suivi.h et suivi.cpp doivent rester
// dans le dossier du croquis, à côté de station-meteo.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/station-meteo de micropython-steami-sample. Le
// fichier d'un langage se continue dans l'autre.

#include <SteamiButtons.h>
#include <SteamiJacdac.h>
#include <SteamiPressure.h>
#include <SteamiScreen.h>

#include "suivi.h"

const uint32_t PERIODE_S = 600;  // une ligne écrite toutes les 10 minutes
const int AIMANTS_PAR_TOUR = 1;
const uint32_t VENT_S = 10;  // durée de la mesure du vent montrée à l'écran
const uint32_t AFFICHAGE_MS = 2000;
const uint32_t GARDE_MS = 5000;  // un module qui redémarre garde sa mesure pendant ce temps
const uint32_t PAUSE_MS = 20;

enum Mesure { TEMPERATURE, HUMIDITE, PRESSION, VENT, LUMIERE, NOMBRE };

struct Grandeur {
  const char* nom;  // entre < et > : la croix en montre une autre
  const char* unite;
  uint8_t decimales;  // à l'écran
};
const Grandeur GRANDEURS[NOMBRE] = {
    {"<Température>", "°C", 1},
    {"<Humidité>", "%", 0},
    {"<Pression>", "hPa", 1},
    {"<Vent>", "tours/min", 0},
    {"<Lumière>", "%", 4},  // sous 10 % ; une décimale au-dessus
};

SteamiScreen ecran;
SteamiButtons boutons;
LongRecorder suivi(ecran, boutons);
JacdacEnvSensor exterieur;
SteamiPressure barometre;
JacdacMagnetSensor anemometre;
JacdacLightSensor luxmetre;

float mesures[NOMBRE] = {NAN, NAN, NAN, NAN, NAN};
uint32_t recues[NOMBRE];  // instant de la dernière mesure reçue, tant qu'elle est gardée
uint32_t lecture = 0;     // instant de la dernière lecture des capteurs

// Les passages de l'aimant et le temps pendant lequel ils ont été guettés.
struct Compteur {
  uint32_t passages = 0;
  uint32_t dureeMs = 0;
  void vider() { passages = dureeMs = 0; }
};
Compteur periode;  // depuis la dernière ligne écrite
Compteur instant;  // pour l'écran
uint32_t vu = 0;   // instant du dernier appel de guetter()

int choix = TEMPERATURE;     // la grandeur montrée
char pageMontree[120] = "";  // les textes déjà à l'écran

// La vitesse moyenne pour ces passages de l'aimant ; NAN sans durée.
float toursParMinute(const Compteur& compteur) {
  if (compteur.dureeMs == 0) {
    return NAN;
  }
  return 60000.0f * compteur.passages / (static_cast<float>(compteur.dureeMs) * AIMANTS_PAR_TOUR);
}

// Garde une mesure reçue ; sans réponse depuis GARDE_MS, la mesure devient NAN.
void garder(Mesure i, float valeur) {
  const uint32_t maintenant = millis();
  if (!isnan(valeur)) {
    mesures[i] = valeur;
    recues[i] = maintenant;
  } else if (maintenant - recues[i] > GARDE_MS) {
    mesures[i] = NAN;
  }
}

// Relit les capteurs. Le vent est compté par guetter().
void lire() {
  float temperature = exterieur.temperature();
  float humidite = exterieur.humidity();
  if (humidite == 0) {  // un Env Sensor encore endormi répond 0 partout
    temperature = humidite = NAN;
  }
  if (temperature > -0.05f && temperature < 0) {
    temperature = 0;  // et non « -0.0 »
  }
  const float pression = barometre.read();
  const float lumiere = luxmetre.lightLevel();
  garder(TEMPERATURE, temperature);
  garder(HUMIDITE, humidite);
  garder(PRESSION, pression);
  garder(LUMIERE, lumiere);
  lecture = millis();
}

// Ajoute aux compteurs le temps passé depuis le dernier appel et le passage de l'aimant.
//
// Le module signale un seul passage, même s'il y en a eu plusieurs. Après un long travail
// (mesures, écriture, écran), si l'aimant tourne trop vite pour qu'un passage au plus soit
// certain, ni ce temps ni ce passage ne comptent : la moyenne n'est pas abaissée.
void guetter(bool longTravail) {
  const bool passage = anemometre.wasDetected();
  const uint32_t maintenant = millis();
  const uint32_t ecart = maintenant - vu;
  vu = maintenant;
  if (!anemometre.isConnected()) {
    instant.vider();
    mesures[VENT] = NAN;
    return;
  }
  // Plus d'un demi-passage attendu, ou vitesse encore inconnue (NAN : comparaison fausse).
  if (longTravail && !(mesures[VENT] * AIMANTS_PAR_TOUR * ecart < 30000)) {
    return;
  }
  for (Compteur* compteur : {&periode, &instant}) {
    compteur->passages += passage;
    compteur->dureeMs += ecart;
  }
  if (instant.dureeMs >= VENT_S * 1000) {
    mesures[VENT] = toursParMinute(instant);
    instant.vider();
  }
}

// L'écran de 128 px (V1a, V1b) coupe les textes de plus de 13 caractères.
bool petitEcran() { return ecran.width() < 200; }

// Une lumière faible garde ses décimales.
uint8_t decimalesLumiere() { return mesures[LUMIERE] >= 10 ? 1 : GRANDEURS[LUMIERE].decimales; }

// Écrit une ligne, avec le vent moyen s'il a été guetté pendant la moitié de la période.
void ecrire() {
  const float vent = periode.dureeMs >= PERIODE_S * 500 ? toursParMinute(periode) : NAN;
  periode.vider();
  char temperature[16];
  char humidite[16];
  char pression[16];
  char vitesse[16];
  char lumiere[16];
  char ligne[LONG_ROW_BYTES];
  formatNumber(mesures[TEMPERATURE], 1, temperature);
  formatNumber(mesures[HUMIDITE], 1, humidite);
  formatNumber(mesures[PRESSION], 1, pression);
  formatNumber(vent, 1, vitesse);
  formatNumber(mesures[LUMIERE], decimalesLumiere(), lumiere);
  snprintf(ligne, sizeof(ligne), "%s;%s;%s;%s;%s", temperature, humidite, pression, vitesse,
           lumiere);
  suivi.record(ligne);  // « nan » donne une case vide
}

// Le titre signale ce qui empêche d'écrire, ou un capteur principal absent.
void ecrireTitre(char* texte, size_t taille) {
  const unsigned long perdues = suivi.lost();
  if (!suivi.ready()) {
    snprintf(texte, taille, "Sans fichier");
  } else if (suivi.waiting() > 0) {
    snprintf(texte, taille, "%d en attente", suivi.waiting());
  } else if (perdues > 0) {
    snprintf(texte, taille, "%lu perdue%s", perdues, perdues > 1 ? "s" : "");
  } else if (isnan(mesures[TEMPERATURE])) {
    snprintf(texte, taille, petitEcran() ? "Sans capteur" : "Capteur absent");
  } else {
    snprintf(texte, taille, isnan(mesures[PRESSION]) ? "Sans pression" : "Météo");
  }
}

// La dernière ligne de l'écran : la durée du relevé, ou ce que fait A.
void ecrireEtat(char* texte, size_t taille) {
  const unsigned long minutes = suivi.timeS() / 60;
  if (suivi.resumeIn() > 0) {
    snprintf(texte, taille, petitEcran() ? "Reprise %lu s" : "Reprise : %lu s",
             static_cast<unsigned long>(suivi.resumeIn()));
  } else if (!suivi.running()) {
    snprintf(texte, taille, suivi.timeS() > 0 ? "A : reprendre" : "A : démarrer");
  } else if (minutes < 60) {
    snprintf(texte, taille, "%lu min", minutes);
  } else {
    snprintf(texte, taille, "%lu h %02lu min", minutes / 60, minutes % 60);
  }
}

// Redessine l'écran si quelque chose a changé ; rend vrai dans ce cas. 14 caractères au
// plus pour le titre et les lignes du bas, 13 sur le petit écran.
bool afficher() {
  const Grandeur& grandeur = GRANDEURS[choix];
  const char* unite = grandeur.unite;
  char valeur[16];
  if (!isnan(mesures[choix])) {
    formatNumber(mesures[choix], choix == LUMIERE ? decimalesLumiere() : grandeur.decimales,
                 valeur);
  } else {
    // « ... » : première mesure du vent en cours.
    strcpy(valeur, choix == VENT && anemometre.isConnected() ? "..." : "--");
    unite = nullptr;
  }
  char titre[24];
  char etat[24];
  ecrireTitre(titre, sizeof(titre));
  ecrireEtat(etat, sizeof(etat));
  const char* detail = suivi.resumeIn() > 0 ? "A : attendre" : grandeur.nom;

  char page[sizeof(pageMontree)];
  snprintf(page, sizeof(page), "%s|%s|%s|%s|%s", titre, valeur, unite != nullptr ? unite : "",
           detail, etat);
  if (strcmp(page, pageMontree) == 0) {
    return false;
  }
  strcpy(pageMontree, page);
  ecran.clear();
  ecran.title(titre);
  ecran.value(valeur, unite);
  ecran.subtitle(detail, etat);
  ecran.show();
  return true;
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  suivi.begin("METEO",
              "temps_s;reprise;temperature_c;humidite_pct;pression_hpa;vent_tr_min;lumiere_pct",
              PERIODE_S);
  lire();  // cherche aussi les modules (0,6 s)
  guetter(true);
}

void loop() {
  const bool aEcrire = suivi.update();  // lit A, une seule fois par tour
  if (suivi.full()) {
    delay(PAUSE_MS);
    return;  // ne rien dessiner : l'écran garde « Fichier plein »
  }
  guetter(false);
  if (!suivi.running()) {
    periode.vider();
  }
  const bool aLire = aEcrire || millis() - lecture >= AFFICHAGE_MS;
  if (aLire) {
    lire();
  }
  if (aEcrire) {
    ecrire();
    pageMontree[0] = '\0';  // record() a pu afficher un message
    if (suivi.full()) {
      return;
    }
  }
  if (boutons.wasPressed(SteamiButton::RIGHT)) {
    choix = (choix + 1) % NOMBRE;
  }
  if (boutons.wasPressed(SteamiButton::LEFT)) {
    choix = (choix + NOMBRE - 1) % NOMBRE;
  }
  if (afficher() || aLire) {
    guetter(true);
  }
  delay(PAUSE_MS);
}
