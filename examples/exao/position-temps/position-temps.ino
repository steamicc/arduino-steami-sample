// ExAO : relever la position d'un mobile au cours du temps, et sa vitesse moyenne.
//
// Un mobile (chariot, balle qui roule, personne qui marche) se déplace en ligne droite
// devant la carte. Le capteur mesure la distance qui les sépare ; le fichier donne le
// graphique position-temps.
//
// Poser la carte debout, le capteur de distance vers le mobile, sans objet entre les
// deux. Le bouton A lance une série de 5 secondes (DUREE_S) : lancer le mobile après
// l'appui, et laisser la main derrière la carte. Un nouvel appui sur A arrête la mesure
// plus tôt et garde les mesures déjà faites.
//
// Le résultat est la vitesse moyenne AU MILIEU DU TRAJET, en cm/s, avec le sens :
// « s'éloigne » ou « s'approche ». Les premiers et les derniers 20 % du trajet ne
// comptent pas : le départ et l'arrêt, souvent lents, s'y confondent avec le repos. Un
// arrêt au milieu du trajet, lui, compte dans la durée. L'écran donne les deux points de
// la courbe qui servent au calcul, à 20 % et à 80 % du trajet : par exemple
// « 420 à 780 mm » et « 1900 à 3700 ms », soit 360 mm en 1,8 s, donc 20 cm/s. Refaire le
// calcul sur le graphique. La console les donne aussi, seule quand l'écran a trop à dire.
//
// Pour un bon résultat, faire un trajet d'au moins 30 cm, en une seconde ou plus.
//
// Autres réponses de l'écran, sans vitesse :
// - « Immobile » : du début à la fin, la distance a changé de moins de SEUIL_MM (5 cm) ;
// - « Trop agité » : les mesures varient trop pour y voir un trajet ;
// - « Aller-retour » : le mobile a fait 5 cm ou plus dans chaque sens (un rebond suffit) ;
// - « Trop rapide » : le geste est trop vif, ou la distance a sauté (une main retirée de
//   devant le capteur, un mur vu quand le mobile est sorti du champ) ;
// - « Trop loin » : le capteur n'a pas vu le mobile pendant un moment (TROU_MAX_MS). Il
//   voit ici jusqu'à environ 1,3 m, moins si le mobile est de côté, trop petit ou trop
//   sombre ;
// - « Série courte » : trop peu de mesures en tout, rien n'est écrit ;
// - « Pas de capteur » : le capteur de distance ne répond pas, ou plus ; les points déjà
//   relevés sont gardés. Si le message revient à la série suivante, redémarrer la carte.
//
// « 12 perdues » compte les mesures manquantes, absentes du fichier, quand il y en a
// beaucoup.
//
// Les mesures (environ 26 par seconde) sont gardées en mémoire, puis écrites d'un coup
// dans le fichier du disque USB de la carte, POSITION.CSV, et sur la console série :
// temps_ms;distance_mm. Le temps est lu après chaque mesure ; ne pas le supposer
// régulier. L'écriture prend plusieurs secondes, pendant lesquelles A ne répond pas.
// temps_ms repart de 0 à chaque série : tracer chaque série à part, en nuage de points.
//
// Un fichier contient au plus 16 000 octets, soit environ 13 séries complètes. Au-delà,
// l'écran dit « fichier plein » : la dernière série peut être coupée, les suivantes vont
// seulement sur la console. Pour repartir d'un fichier vide, tenir le bouton B pendant le
// démarrage jusqu'au message « Effacement ». La carte ne garde qu'un seul fichier,
// partagé avec les autres programmes : si un autre est là, l'écran le dit (B l'efface, A
// continue sans fichier). Pour voir le fichier sur le lecteur STEAMI, débrancher le câble
// USB, et la batterie si elle est branchée, puis rebrancher (le bouton Reset ne suffit
// pas). « sans fichier » ou « incomplet » : l'écriture a échoué.
//
// Matériel : la carte seule, toutes révisions, et un mobile. Un carton clair fixé sur le
// mobile, face à la carte, aide le capteur à le voir.
//
// Fichiers à garder ensemble : releve.h, releve.cpp, distance_rapide.h et
// distance_rapide.cpp doivent rester dans le dossier du croquis, à côté de
// position-temps.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/position-temps de micropython-steami-sample. Le
// fichier d'un langage se continue dans l'autre.

#include <SteamiButtons.h>
#include <SteamiScreen.h>

#include "distance_rapide.h"
#include "releve.h"

const int DUREE_S = 5;
const int SEUIL_MM = 50;           // en dessous, le mobile est dit immobile
const int BRUITS = 8;              // un trajet vaut au moins 8 fois le bruit des mesures
const double SAUT = 2.5;           // en mm par ms : plus vite que cela, la distance a sauté
const int POINTS_MIN = 4;          // au milieu du trajet, pour donner une vitesse
const uint32_t TROU_MAX_MS = 300;  // sans voir le mobile plus longtemps : « Trop loin »
const int PERDUES_MAX = 10;        // en % : au-delà, l'écran donne les mesures perdues
const int MESURES_MIN = 10;
const int MESURES_MAX = DUREE_S * 40;  // place réservée, plus que ne donne le capteur
const uint32_t PAUSE_MS = 10;
const uint32_t MUET_MS = 10;     // une lecture ratée plus vite : le capteur ne répond pas
const uint32_t BLOQUE_MS = 200;  // ratée après une aussi longue attente : non plus

const char* const DEMARRER = "A : démarrer";
const char* const PAS_DE_CAPTEUR = "Pas de capteur";

SteamiScreen ecran;
SteamiButtons boutons;
DistanceRapide distance;
Recorder releve(ecran, boutons);
bool rapide = false;  // le capteur est réglé et répond

// La série : l'instant (ms) et la distance (mm) de chaque mesure.
int temps[MESURES_MAX];
int distances[MESURES_MAX];

// Pour le calcul : la série sans ses mesures fausses, et sa courbe lissée.
int bonsTemps[MESURES_MAX];
int bonnesDistances[MESURES_MAX];
int courbe[MESURES_MAX];

// Ce que dit une série : la réponse et la variation de la distance ; puis les deux
// points du calcul, en ms et mm, à zéro sans vitesse.
struct Trajet {
  const char* reponse;
  int variation;
  int t20;
  int x20;
  int t80;
  int x80;
};

// Ce qui s'est passé pendant la mesure.
struct Mesure {
  int nombre;     // mesures gardées
  int perdues;    // mesures sans distance
  uint32_t trou;  // plus long moment sans mesure, en ms
  bool muet;      // le capteur a cessé de répondre
};

// La courbe sans ses mesures fausses isolées : médiane de chaque mesure et de ses
// voisines. Il faut cinq mesures ou plus.
void lisser(const int* ds, int n, int* ys) {
  for (int i = 0; i < n; i++) {
    int debut = max(0, min(i - 2, n - 5));  // aux deux bouts : les cinq premières ou dernières
    int cinq[5];
    for (int k = 0; k < 5; k++) {  // range chaque valeur à sa place parmi les précédentes
      int place = k;
      while (place > 0 && cinq[place - 1] > ds[debut + k]) {
        cinq[place] = cinq[place - 1];
        place--;
      }
      cinq[place] = ds[debut + k];
    }
    ys[i] = cinq[2];
  }
}

// L'instant du passage de la courbe en x, entre les mesures i - 1 et i.
int passage(const int* ts, const int* ys, int i, int x) {
  double part = (double)((ts[i] - ts[i - 1]) * (x - ys[i - 1])) / (ys[i] - ys[i - 1]);
  return lrint(ts[i - 1] + part);
}

Trajet analyser(const int* ts, const int* ds, int n) {
  int* ys = courbe;
  lisser(ds, n, ys);
  int ecarts = 0;
  int bons = 0;
  for (int i = 0; i < n; i++) {
    int ecart = abs(ds[i] - ys[i]);
    ecarts += ecart;
    if (ecart < SEUIL_MM) {
      bonsTemps[bons] = ts[i];
      bonnesDistances[bons] = ds[i];
      bons++;
    }
  }
  double bruit = (double)ecarts / n;
  // Une mesure fausse décale encore un peu la médiane de ses voisines : l'ôter, puis
  // recommencer.
  if (bons >= MESURES_MIN / 2) {
    ts = bonsTemps;
    n = bons;
    lisser(bonnesDistances, n, ys);
  }

  // Le niveau de départ, celui d'arrivée, et le plus grand trajet dans chaque sens.
  int depart = ys[0];
  int variation = ys[n - 1] - depart;
  int bas = depart;
  int haut = depart;
  int eloignement = 0;
  int approche = 0;
  for (int i = 0; i < n; i++) {
    bas = min(bas, ys[i]);
    haut = max(haut, ys[i]);
    eloignement = max(eloignement, ys[i] - bas);
    approche = max(approche, haut - ys[i]);
  }
  int plusGrand = max(eloignement, approche);
  if (plusGrand >= SEUIL_MM && plusGrand < BRUITS * bruit) {
    return {"Trop agité", variation, 0, 0, 0, 0};
  }
  if (min(eloignement, approche) >= SEUIL_MM) {
    return {"Aller-retour", variation, 0, 0, 0, 0};
  }
  if (abs(variation) < SEUIL_MM) {
    return {"Immobile", variation, 0, 0, 0, 0};
  }

  // Une main retirée, un mur derrière le mobile : un saut fausserait les niveaux et la
  // vitesse.
  for (int i = 1; i < n; i++) {
    if (abs(ys[i] - ys[i - 1]) > SAUT * (ts[i] - ts[i - 1])) {
      return {"Trop rapide", variation, 0, 0, 0, 0};
    }
  }

  // Une hésitation ou un petit recul fait repasser la courbe au même niveau. Garder le
  // premier passage à 80 % et le dernier passage à 20 % avant lui : entre les deux, le
  // mobile va vraiment d'un niveau à l'autre, et t80 vient après t20.
  int sens = variation > 0 ? 1 : -1;
  int x20 = depart + (int)lrint(0.2 * variation);
  int x80 = depart + (int)lrint(0.8 * variation);
  int fin = 0;
  while (sens * (ys[fin] - x80) < 0) {
    fin++;
  }
  int debut = fin;
  while (sens * (ys[debut - 1] - x20) >= 0) {
    debut--;
  }
  int t20 = passage(ts, ys, debut, x20);
  int t80 = passage(ts, ys, fin, x80);
  if (fin - debut < POINTS_MIN || t80 <= t20) {
    return {"Trop rapide", variation, 0, 0, 0, 0};
  }
  return {sens > 0 ? "s'éloigne" : "s'approche", variation, t20, x20, t80, x80};
}

// 14 caractères au plus par ligne de détail, 13 sur la dernière (écran de 128 px).
void afficher(const char* valeur, const char* unite, const char* detail1,
              const char* detail2 = nullptr, const char* detail3 = nullptr) {
  // Sur l'écran de 128 px (V1a, V1b), le titre entier serait coupé et l'unité toucherait
  // les détails : un titre court, et la valeur 10 px plus haut.
  bool petit = ecran.width() < 200;
  ecran.clear();
  ecran.title(petit ? "Position" : "Position-temps");
  ecran.value(valeur, unite, SteamiAt::CENTER, nullptr, STEAMI_WHITE, 2, petit ? -10 : 0);
  ecran.subtitle(detail1, detail2, detail3);
  ecran.show();
}

// Remplit temps et distances. Ni écran ni fichier pendant la mesure : ils la
// retarderaient.
Mesure mesurer() {
  int n = 0;
  int perdues = 0;
  int muettes = 0;
  uint32_t trou = 0;
  distance.lire();  // à jeter : elle peut dater d'avant l'appui
  uint32_t debut = millis();
  uint32_t vue = debut;
  while (n < MESURES_MAX) {
    uint32_t avant = millis();
    int mm = distance.lire();  // attend la mesure suivante
    uint32_t instant = millis();
    if (instant - debut >= DUREE_S * 1000UL) {
      break;
    }
    if (mm > 0) {
      trou = max(trou, instant - vue);
      vue = instant;
      temps[n] = instant - debut;
      distances[n] = mm;
      n++;
      muettes = 0;
    } else {
      // Sans cible, la réponse vient après l'attente d'une mesure ; sans capteur, tout
      // de suite. Une seule réponse immédiate peut être une mesure qui attendait.
      uint32_t attente = instant - avant;
      if (attente > BLOQUE_MS) {
        muettes = 3;
      } else if (attente < MUET_MS) {
        muettes++;
      } else {
        muettes = 0;
        perdues++;
      }
      if (muettes == 3) {
        break;
      }
      delay(PAUSE_MS);
    }
    if (boutons.wasPressed(SteamiButton::A)) {
      break;
    }
  }
  trou = max(trou, (uint32_t)millis() - vue);
  int origine = temps[0];
  for (int i = 0; i < n; i++) {  // la première mesure est à 0
    temps[i] -= origine;
  }
  return {n, perdues, trou, muettes == 3};
}

void ecrireLigne(int i, char* ligne, size_t taille) {
  snprintf(ligne, taille, "%d;%d", temps[i], distances[i]);
}

// Écrit la série ; rend ce qu'il faut en dire à l'écran, ou nullptr si tout est écrit.
const char* enregistrer(int n) {
  releve.retry();  // après une écriture refusée : un seul nouvel essai par série
  int ecrites = releve.recordAll(n, ecrireLigne);
  if (ecrites == n) {
    return nullptr;
  }
  if (releve.full()) {
    return "fichier plein";
  }
  return ecrites > 0 ? "incomplet" : "sans fichier";
}

// Montre la vitesse entre les deux points du trajet, et le calcul sur la console.
// detail1 et detail2 : ce qu'il faut dire du fichier et des mesures perdues, ou nullptr.
void montrerVitesse(const Trajet& trajet, const char* detail1, const char* detail2) {
  char vitesse[16];
  char unite[24];
  char ligne[96];
  // Des millimètres par milliseconde sont des mètres par seconde.
  formatNumber(100.0 * abs(trajet.x80 - trajet.x20) / (trajet.t80 - trajet.t20), 1, vitesse);
  snprintf(unite, sizeof(unite), "cm/s %s", trajet.reponse);
  snprintf(ligne, sizeof(ligne), "Trajet : %d mm, %s", trajet.variation, trajet.reponse);
  Serial.println(ligne);
  snprintf(ligne, sizeof(ligne), "À 20 %% : %d mm à %d ms ; à 80 %% : %d mm à %d ms", trajet.x20,
           trajet.t20, trajet.x80, trajet.t80);
  Serial.println(ligne);
  snprintf(ligne, sizeof(ligne), "Vitesse moyenne entre ces deux points : %s cm/s", vitesse);
  Serial.println(ligne);
  if (detail2 != nullptr) {
    // Trois lignes au plus : les deux points laissent leur place, la console les donne.
    afficher(vitesse, unite, detail1, detail2);
    return;
  }
  char positions[32];
  char instants[32];
  snprintf(positions, sizeof(positions), "%d à %d mm", trajet.x20, trajet.x80);
  snprintf(instants, sizeof(instants), "%d à %d ms", trajet.t20, trajet.t80);
  afficher(vitesse, unite, positions, instants, detail1 != nullptr ? detail1 : DEMARRER);
}

void serie() {
  afficher("...", nullptr, "Mesure", "A : arrêter");
  rapide = rapide || distance.regler();
  if (!rapide) {
    Serial.println(PAS_DE_CAPTEUR);
    afficher("--", nullptr, PAS_DE_CAPTEUR, DEMARRER);
    return;
  }
  Mesure mesure = mesurer();
  int n = mesure.nombre;
  if (mesure.muet || mesure.trou > TROU_MAX_MS) {
    // Cible hors de portée, ou capteur en panne ? Un capteur qui répond accepte le
    // réglage.
    rapide = distance.regler() && !mesure.muet;
  }
  const char* details[2] = {nullptr, nullptr};  // du fichier, puis des mesures perdues
  int nombre = 0;
  if (n >= MESURES_MIN) {
    details[0] = enregistrer(n);
    nombre = details[0] != nullptr ? 1 : 0;
  }
  char perdues[24];
  if (mesure.perdues * 100 > PERDUES_MAX * (n + mesure.perdues)) {
    snprintf(perdues, sizeof(perdues), "%d perdues", mesure.perdues);
    details[nombre++] = perdues;
  }
  const char* reponse;
  if (!rapide) {
    reponse = PAS_DE_CAPTEUR;
  } else if (mesure.trou > TROU_MAX_MS) {
    reponse = "Trop loin";
  } else if (n < MESURES_MIN) {
    reponse = "Série courte";
  } else {
    Trajet trajet = analyser(temps, distances, n);
    if (trajet.t80 != 0) {
      montrerVitesse(trajet, details[0], details[1]);
      return;
    }
    reponse = trajet.reponse;
  }
  Serial.println(reponse);
  if (nombre < 2) {
    details[nombre] = DEMARRER;
  }
  afficher("--", nullptr, reponse, details[0], details[1]);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  releve.begin("POSITION", "temps_ms;distance_mm");
  rapide = distance.regler();
  boutons.wasPressed(SteamiButton::A);  // un appui pendant le démarrage ne compte pas
  afficher("--", nullptr, DEMARRER);
}

void loop() {
  if (boutons.wasPressed(SteamiButton::A)) {
    serie();
    boutons.wasPressed(SteamiButton::A);  // oublie un appui pendant l'écriture
  }
  delay(PAUSE_MS);
}
