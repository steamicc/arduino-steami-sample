// ExAO : mesurer comment la lumière reçue diminue quand on s'éloigne d'une lampe.
//
// Activité nouvelle, qui prolonge la fiche Étudier l'énergie de la lumière du projet The
// Dexter Lab (Wiki@LAB), CC BY-SA 4.0.
//
// Un module Solar Sensor regarde la lampe, et le capteur de distance de la carte mesure à
// combien elle se trouve. Si la lumière est divisée par 4 quand la distance double (loi en
// carré inverse), le produit lumière × distance² est le même à chaque point.
//
// Montage, dans une pièce sombre :
// - un carton clair, vertical, dans le plan du filament ou de la LED de la lampe, qui
//   touche son bord. Le capteur de distance vise ce carton, jamais la lampe ;
// - la carte debout, face au carton, et le module Solar Sensor à côté d'elle, dans le même
//   plan, face à la lampe et à sa hauteur. Fixer les deux sur un même support, à déplacer
//   en ligne droite ;
// - le capteur de distance voit un cône, large d'environ la moitié de la distance (calcul) :
//   prendre si possible un carton de cette largeur. Rien ne doit entrer dans le cône avant
//   lui : la table peut donner une distance trop courte, sans refus. Surélever le tout du
//   quart de la plus grande distance ;
// - murs clairs loin de la lampe, table couverte de sombre ;
// - vérifier une distance à la règle, du module au centre de l'ampoule (ou à la LED). Si
//   l'écran donne 2 cm de trop peu, mettre DECALAGE_MM à 20.
//
// Déroulé :
// 1. Lampe éteinte, B mesure la lumière de fond : celle de la pièce et de l'écran de la
//    carte.
// 2. Allumer la lampe, et attendre une lumière stable.
// 3. Placer le support : l'écran donne la distance et la lumière. A enregistre un point.
//    Retirer la main : la mesure commence après 2 secondes et en dure environ 4. A
//    l'arrête.
// 4. Recommencer à d'autres distances. Refaire le fond, lampe éteinte, si la lumière de la
//    pièce change.
//
// Un point est la moyenne de 20 lectures. L'écran montre la lumière corrigée (reçue moins
// fond), la distance et le produit ; la console, l'écart-type. Un point refusé n'est ni
// écrit ni compté :
// - « Capteur saturé » : une lecture atteint SATURATION, valeur provisoire. Éloigner le
//   support. Si des points proches donnent tous la même lumière, le module sature plus
//   bas : baisser ce réglage ;
// - « Lumière varie », « Distance varie » : lectures trop dispersées (réglages
//   ECART_LUMIERE et ECART_MM). Lampe instable ou qui scintille sur le secteur, ombre qui
//   passe, support qui bouge ;
// - « Carton non vu » : carton absent, trop petit ou trop loin (le capteur voit ici jusqu'à
//   environ 1,3 m). Si le message reste, redémarrer la carte ;
// - « Solar absent » : module débranché ;
// - « Trop sombre » : la lampe n'ajoute rien de net au fond. Elle est éteinte ou trop loin ;
// - « Fond à mesurer » : faire d'abord l'étape 1, à refaire après chaque démarrage.
// Un fond refusé laisse en service le précédent. Un fond pris par erreur lampe allumée
// n'est pas toujours refusé et fausse les points : vérifier sa valeur à l'écran.
//
// Ce que dit la mesure : le pourcentage est une fraction de la plus grande valeur du
// module, pas un éclairement en lux. On ne sait pas si cette valeur double quand la lumière
// double. Un produit qui change peut donc venir du module, mais aussi :
// - de la lampe : la loi vaut pour une petite source, pas près d'une lampe large ou à
//   réflecteur ;
// - de la pièce : murs, table et carton renvoient la lumière de la lampe. Le fond pris
//   lampe éteinte ne la retire pas, et le produit monte de loin. Pour la retirer, à chaque
//   distance : lampe allumée, un petit cache entre elle et le module, B, puis enlever le
//   cache et A.
//
// Chaque point est écrit sur la console série (115200 bauds) et dans le fichier du disque
// USB de la carte, CARRE.CSV : point;distance_cm;lumiere_pct;fond_pct;corrigee_pct;produit.
// La carte n'a qu'un fichier, partagé avec les autres programmes : si un autre est là,
// l'écran le dit (B l'efface, A continue sans fichier). Après un redémarrage, les points
// s'ajoutent après une ligne vide et repartent de 1. Pour vider le fichier, tenir B au
// démarrage jusqu'à « Effacement ». Pour le voir sur le lecteur STEAMI, débrancher l'USB et
// la batterie, puis rebrancher (Reset ne suffit pas). Il contient au moins 400 points ;
// ensuite, « fichier plein » : le copier, puis le vider. « sans fichier » : pas de disque,
// ou écriture refusée (nouvel essai au point suivant).
//
// Matériel : un module Solar Sensor du Climate Action Kit de Forward Education, branché sur
// le connecteur Jacdac de la carte (ne pas y brancher la Breakout Board du kit), une lampe
// et un carton.
//
// Fichiers à garder ensemble : releve.h, releve.cpp, distance_rapide.h et
// distance_rapide.cpp doivent rester dans le dossier du croquis, à côté de
// inverse-carre.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/inverse-carre de micropython-steami-sample. Le
// fichier d'un langage se continue dans l'autre.

#include <SteamiButtons.h>
#include <SteamiJacdac.h>
#include <SteamiScreen.h>

#include "distance_rapide.h"
#include "releve.h"

const int DECALAGE_MM = 0;          // à ajouter à la distance
const int LECTURES = 20;            // par point
const double ECART_LUMIERE = 5;     // écart-type accepté, en % de la lumière moyenne
const double ECART_PLANCHER = 0.3;  // et toujours accepté, en points de %
const double ECART_MM = 10;         // écart-type accepté pour la distance
const double SATURATION = 99;       // en % ; valeur provisoire

const uint32_t ATTENTE_MS = 2000;   // le temps de retirer la main
const uint32_t LECTURE_MS = 203;    // entre lectures (200 : piégé par une lampe à 100 Hz)
const int MANQUES_MAX = 5;          // lectures manquées acceptées
const uint32_t RESULTAT_MS = 6000;  // durée d'affichage d'un résultat
const uint32_t AFFICHAGE_MS = 500;
const uint32_t PAUSE_MS = 20;
const char* const DEUX_ACTIONS = "A point B fond";

SteamiScreen ecran;
SteamiButtons boutons;
JacdacSolarSensor capteur;
DistanceRapide distance;  // une mesure en 40 ms, jusqu'à environ 1,3 m
Recorder releve(ecran, boutons);

double fond = NAN;       // lumière sans la lampe, en %
int point = 0;           // numéro du dernier point enregistré
bool resultat = false;   // l'écran montre un résultat
uint32_t dessin = 0;     // instant du dernier affichage
char page[100] = "";     // la page affichée

// Ce que donnent les lectures d'un fond ou d'un point.
struct Mesure {
  bool arretee;       // par A
  const char* refus;  // la raison de la refuser, ou nullptr
  double lumiere;
  double ecart;  // écart-type de la lumière
  double mm;
};

// Les colonnes de distance_cm à produit.
struct Point {
  char distance[16];
  char lumiere[16];
  char fond[16];
  char corrigee[16];
  long produit;
};

void moyenneEtEcart(const double* valeurs, int n, double& moyenne, double& ecart) {
  double somme = 0;
  for (int i = 0; i < n; i++) {
    somme += valeurs[i];
  }
  moyenne = somme / n;
  double carres = 0;
  for (int i = 0; i < n; i++) {
    carres += (valeurs[i] - moyenne) * (valeurs[i] - moyenne);
  }
  ecart = sqrt(carres / n);
}

// La raison de refuser ces lectures de lumière, ou nullptr.
const char* refusLumiere(const double* lumieres, int n, double moyenne, double ecart) {
  for (int i = 0; i < n; i++) {
    if (lumieres[i] >= SATURATION) {
      return "Capteur saturé";
    }
  }
  if (ecart > max(ECART_PLANCHER, moyenne * ECART_LUMIERE / 100)) {
    return "Lumière varie";
  }
  return nullptr;
}

// Les colonnes, calculées sur les valeurs arrondies qui sont écrites.
void calculer(double lumiere, double lumiereFond, double mm, Point& colonnes) {
  const long centiemes = lrint(100 * lumiere);
  const long centiemesFond = lrint(100 * lumiereFond);
  const long millimetres = lrint(mm);
  const long corrigee = centiemes - centiemesFond;
  // En entiers : aucun chiffre perdu.
  colonnes.produit = ((int64_t)corrigee * millimetres * millimetres + 5000) / 10000;
  formatNumber(millimetres / 10.0f, 1, colonnes.distance);
  formatNumber(centiemes / 100.0f, 2, colonnes.lumiere);
  formatNumber(centiemesFond / 100.0f, 2, colonnes.fond);
  formatNumber(corrigee / 100.0f, 2, colonnes.corrigee);
}

// Redessine l'écran, seulement si quelque chose a changé. 14 caractères au plus par ligne de
// détail, 13 sur la dernière (écran de 128 px).
void afficher(const char* valeur, const char* detail1, const char* detail2) {
  const char* fichier = nullptr;
  if (!releve.ready()) {
    fichier = releve.full() ? "fichier plein" : "sans fichier";
  }
  char nouvelle[sizeof(page)];
  snprintf(nouvelle, sizeof(nouvelle), "%s|%s|%s|%s", valeur, detail1, detail2,
           fichier != nullptr ? fichier : "");
  if (strcmp(nouvelle, page) == 0) {
    return;
  }
  strcpy(page, nouvelle);
  const bool nombre = strcmp(valeur, "--") != 0 && strcmp(valeur, "...") != 0;
  const bool petit = ecran.width() < 200;  // 128 px (V1a, V1b)
  ecran.clear();
  ecran.title("Inverse carré");
  // Sur le petit écran, 10 px plus haut : l'unité toucherait les détails.
  ecran.value(valeur, nombre ? "%" : nullptr, SteamiAt::CENTER, nullptr, STEAMI_WHITE, 2,
              petit ? -10 : 0);
  if (petit && fichier == nullptr && strcmp(detail2, DEUX_ACTIONS) == 0) {
    ecran.subtitle(detail1, "A : point", "B : fond");  // en dernière ligne, il serait coupé
  } else {
    ecran.subtitle(detail1, detail2, fichier);
  }
  ecran.show();
}

// Lit la distance de la lampe au module en mm ; rend faux si le carton n'est pas vu.
bool lireDistance(int& mm) {
  mm = distance.lire();
  if (mm <= 0) {
    return false;
  }
  mm += DECALAGE_MM;
  return true;
}

// Attend la fin exacte de la durée ; rend faux si A est appuyé.
bool attendre(uint32_t depart, uint32_t dureeMs) {
  while (!boutons.wasPressed(SteamiButton::A)) {
    const uint32_t passe = millis() - depart;
    if (passe >= dureeMs) {
      return true;
    }
    delay(min(PAUSE_MS, dureeMs - passe));
  }
  return false;
}

// Mesure le fond, ou un point (avecDistance).
Mesure mesurer(bool avecDistance) {
  Mesure mesure = {true, nullptr, 0, 0, 0};
  // La même page pour le fond et pour un point : l'écran éclaire aussi le module.
  afficher("...", "Mesure", "A : arrêter");
  if (!attendre(millis(), ATTENTE_MS)) {
    return mesure;
  }
  double lumieres[LECTURES];
  double distances[LECTURES];
  int prises = 0;
  int manques = 0;
  int mm = 0;
  if (avecDistance) {
    lireDistance(mm);  // à jeter : elle peut dater d'avant l'attente
  }
  while (prises < LECTURES) {
    const uint32_t depart = millis();
    const float lumiere = capteur.lightLevel();
    const bool vu = !avecDistance || lireDistance(mm);
    const bool absent = isnan(lumiere);
    if (absent || !vu) {
      manques++;
      if (manques > MANQUES_MAX) {
        mesure.arretee = false;
        mesure.refus = absent ? "Solar absent" : "Carton non vu";
        return mesure;
      }
    } else {
      lumieres[prises] = lumiere;
      distances[prises] = mm;
      prises++;
    }
    if (!attendre(depart, LECTURE_MS)) {
      return mesure;
    }
  }
  mesure.arretee = false;
  double ecartMm;
  moyenneEtEcart(lumieres, LECTURES, mesure.lumiere, mesure.ecart);
  moyenneEtEcart(distances, LECTURES, mesure.mm, ecartMm);

  char texte[16];
  char bilan[80];
  int place = snprintf(bilan, sizeof(bilan), "Écart-type : lumière %s point",
                       formatNumber(mesure.ecart, 2, texte));
  if (avecDistance) {
    snprintf(bilan + place, sizeof(bilan) - place, ", distance %s mm",
             formatNumber(ecartMm, 1, texte));
  }
  Serial.println(bilan);

  mesure.refus = refusLumiere(lumieres, LECTURES, mesure.lumiere, mesure.ecart);
  if (mesure.refus == nullptr && ecartMm > ECART_MM) {
    mesure.refus = "Distance varie";
  }
  return mesure;
}

// Mesure la lumière sans la lampe ; rend faux si A l'arrête.
bool mesurerFond() {
  const Mesure mesure = mesurer(false);
  if (mesure.arretee) {
    return false;
  }
  if (mesure.refus != nullptr) {
    afficher("--", mesure.refus, "fond refusé");
  } else {
    fond = mesure.lumiere;
    char texte[16];
    afficher(formatNumber(fond, 2, texte), "fond mesuré", "allumer lampe");
  }
  return true;
}

// Mesure et enregistre un point ; rend faux si A l'arrête.
bool mesurerPoint() {
  if (isnan(fond)) {
    afficher("--", "Fond à mesurer", "B : fond");
    return true;
  }
  const Mesure mesure = mesurer(true);
  if (mesure.arretee) {
    return false;
  }
  Point colonnes;
  calculer(mesure.lumiere, fond, mesure.mm, colonnes);
  const char* refus = mesure.refus;
  if (refus == nullptr &&
      (mesure.lumiere - fond <= max(mesure.ecart, 0.005) || colonnes.produit <= 0)) {
    refus = "Trop sombre";
  }
  if (refus != nullptr) {
    afficher("--", refus, "point refusé");
    return true;
  }
  point++;
  releve.retry();  // après une écriture refusée : un nouvel essai par point
  const bool plein = releve.full();
  char ligne[100];
  snprintf(ligne, sizeof(ligne), "%d;%s;%s;%s;%s;%ld", point, colonnes.distance,
           colonnes.lumiere, colonnes.fond, colonnes.corrigee, colonnes.produit);
  releve.record(ligne);
  if (releve.full() && !plein) {
    attendre(millis(), ATTENTE_MS);  // la consigne de releve.cpp
  }
  char detail1[32];
  char detail2[32];
  snprintf(detail1, sizeof(detail1), "%d : %s cm", point, colonnes.distance);
  snprintf(detail2, sizeof(detail2), "prod. %ld", colonnes.produit);
  afficher(colonnes.corrigee, detail1, detail2);
  return true;
}

// La lumière et la distance du moment, pour placer le support.
void afficherDirect() {
  const float lumiere = capteur.lightLevel();
  int mm;
  const bool vu = lireDistance(mm);
  char texte[16];
  char detail[32];
  if (isnan(lumiere)) {
    strcpy(detail, "Solar absent");
  } else if (isnan(fond)) {
    strcpy(detail, "lampe éteinte");
  } else if (!vu) {
    strcpy(detail, "Carton non vu");
  } else {
    snprintf(detail, sizeof(detail), "à %s cm", formatNumber(mm / 10.0f, 1, texte));
  }
  afficher(isnan(lumiere) ? "--" : formatNumber(lumiere, 1, texte), detail,
           isnan(fond) ? "B : fond" : DEUX_ACTIONS);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  releve.begin("CARRE", "point;distance_cm;lumiere_pct;fond_pct;corrigee_pct;produit");
  distance.regler();
  capteur.lightLevel();  // cherche le module (0,6 s) avant la première page
  boutons.wasPressed(SteamiButton::A);  // un appui pendant le démarrage ne compte pas
  boutons.wasPressed(SteamiButton::B);
  afficherDirect();
  dessin = millis();
}

void loop() {
  const bool appuiA = boutons.wasPressed(SteamiButton::A);
  const bool appuiB = boutons.wasPressed(SteamiButton::B);
  if (appuiA || appuiB) {
    resultat = appuiA ? mesurerPoint() : mesurerFond();
    boutons.wasPressed(SteamiButton::A);  // oublie les appuis pendant la mesure
    boutons.wasPressed(SteamiButton::B);
    dessin = millis();
    if (!resultat) {
      afficherDirect();
    }
  } else if (millis() - dessin >= (resultat ? RESULTAT_MS : AFFICHAGE_MS)) {
    resultat = false;
    dessin = millis();
    afficherDirect();
  }
  delay(PAUSE_MS);
}
