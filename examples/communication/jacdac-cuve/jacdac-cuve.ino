// Récupérateur d'eau de pluie Jacdac : le module Sonar Sensor, placé au-dessus
// de l'eau et dirigé vers le bas, mesure la distance jusqu'à la surface.
// L'écran affiche le niveau de la cuve en pourcentage et l'anneau allume de 0
// à 8 LED en bleu. Sous 20 %, l'anneau passe au rouge et un bip sonne une
// fois ; il faut remonter au-dessus de 25 % pour revenir à la normale : cet
// écart évite les bips répétés. Des vagues ou un écho peuvent faire sauter la
// distance : le croquis garde la médiane des 5 dernières mesures.
//
// Réglage : appuyer sur A quand la distance correspond à la cuve vide, sur B
// quand elle correspond à la cuve pleine. Au départ, vide = 100 cm et
// pleine = 20 cm. La distance « vide » doit dépasser la distance « pleine »
// d'au moins 5 cm, sinon le réglage est refusé. Pour une petite cuve,
// enregistrer d'abord la distance « pleine ». Le réglage est oublié quand la
// carte s'éteint.
//
// Pour essayer sans cuve : poser une feuille ou un livre sur la table, tenir le
// module au-dessus, dirigé vers le bas, puis le monter et le descendre.
//
// Matériel : le module Sonar Sensor du Climate Action Kit de Forward Education
// et un anneau de LED (LED Lights du même kit, ou RGB Ring du kit Jacdac A de
// KittenBot), branchés sur le connecteur Jacdac de la carte, l'écran, les
// boutons A et B, et le buzzer. Garder les modules et la carte au sec, hors de
// portée de l'eau et de la pluie. Sans un des modules, le croquis continue avec
// l'autre ; sans le Sonar Sensor, l'écran le dit et l'anneau s'éteint.
//
// Alimentation : les modules sont alimentés par le connecteur Jacdac de la
// carte ; la bibliothèque y limite le courant de l'anneau.
//
// Bibliothèque : STeaMi, avec SteamiJacdac.
//
// Pas encore essayé avec les vrais modules.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
SteamiButtons boutons;
JacdacSonarSensor capteur;
JacdacRgbRing anneau;

const float VIDE = 100;         // cm entre le module et l'eau, cuve vide, avant le réglage
const float PLEINE = 20;        // cm, cuve pleine
const float ECART_MIN = 5;      // cm au moins entre « vide » et « pleine »
const int SEUIL_ALERTE = 20;    // %, en dessous : alerte
const int SEUIL_REPRISE = 25;   // %, au-dessus : fin de l'alerte
const int MESURES = 5;          // nombre de mesures de la médiane
const int NB_LED = 8;
const int DUREE_REFUS = 8;      // tours de 200 ms pendant lesquels le refus reste affiché
const int ABSENT = -1;          // pas de niveau sans mesure

float vide = VIDE;
float pleine = PLEINE;
float lectures[MESURES];  // les dernières distances, la plus ancienne en premier
int nbLectures = 0;
bool basse = false;
int refus = 0;
String affiche;  // ce que montre l'écran
String image;    // ce que montre l'anneau
int tours = 0;   // depuis le dernier envoi à l'anneau
const int RAPPEL = 10;  // tours : image renvoyée à l'anneau, s'il a redémarré

// La valeur du milieu : un saut isolé ne compte pas.
float mediane() {
  float triees[MESURES];
  for (int i = 0; i < MESURES; i++) {  // tri par insertion d'une copie
    int j = i;
    while (j > 0 && triees[j - 1] > lectures[i]) {
      triees[j] = triees[j - 1];
      j--;
    }
    triees[j] = lectures[i];
  }
  return triees[MESURES / 2];
}

void ajouter(float distance) {
  if (nbLectures == MESURES) {  // oublier la plus ancienne
    for (int i = 1; i < MESURES; i++) {
      lectures[i - 1] = lectures[i];
    }
    nbLectures--;
  }
  lectures[nbLectures] = distance;
  nbLectures++;
}

// Le niveau de la cuve de 0 à 100.
int niveau(float distance) {
  return lrintf(constrain((vide - distance) * 100 / (vide - pleine), 0.0f, 100.0f));
}

// Vrai si « vide » est assez loin de « pleine ».
bool reglageValide(float distanceVide, float distancePleine) {
  return distanceVide - distancePleine >= ECART_MIN;
}

// Vrai si la réserve est basse ; « basse » dit si elle l'était déjà.
bool estBasse(int pourcent) {
  if (basse) {
    return pourcent <= SEUIL_REPRISE;
  }
  return pourcent < SEUIL_ALERTE;
}

// Toutes les LED pendant l'alerte, aucune sans mesure.
int ledAllumees(int pourcent, bool alerte) {
  if (pourcent == ABSENT) {
    return 0;
  }
  if (alerte) {
    return NB_LED;
  }
  return lrintf(pourcent * NB_LED / 100.0f);
}

void dessinerAnneau(int nombre, bool alerte) {
  for (int i = 0; i < NB_LED; i++) {
    int rouge = 0;
    int bleu = 0;
    if (i < nombre) {
      rouge = alerte ? 255 : 0;
      bleu = alerte ? 0 : 255;
    }
    anneau.setPixel(i, rouge, 0, bleu);
  }
  anneau.show();
}

void afficher(int pourcent, bool alerte) {
  String nouveau = String(pourcent) + " " + alerte + " " + (refus > 0);
  if (nouveau == affiche) {
    return;
  }
  affiche = nouveau;
  ecran.clear();
  ecran.title("CUVE");
  if (pourcent == ABSENT) {
    ecran.subtitle("Module absent", STEAMI_LIGHT);
  } else {
    ecran.value(pourcent, "%", alerte ? STEAMI_RED : STEAMI_WHITE);
    if (refus > 0) {
      ecran.subtitle("Réglage refusé", STEAMI_LIGHT);
    } else if (alerte) {
      ecran.subtitle("Réserve basse", STEAMI_RED);
    } else {
      ecran.subtitle("A : vide", "B : pleine", STEAMI_LIGHT);
    }
  }
  ecran.show();
}

void setup() {
  Serial.begin(115200);  // un module absent y est signalé (J01)
  ecran.begin();
  boutons.begin();
}

void loop() {
  float distance = capteur.distance();
  bool reglerVide = boutons.wasPressed(SteamiButton::A);
  bool reglerPleine = boutons.wasPressed(SteamiButton::B);
  bool absent = isnan(distance);
  if (absent) {
    nbLectures = 0;
    refus = 0;
  } else {
    ajouter(distance);
  }

  // Au début, et après un débranchement, attendre d'avoir assez de mesures.
  if (!absent && nbLectures < MESURES) {
    delay(200);
    return;
  }

  int pourcent = ABSENT;
  if (!absent) {
    float lissee = mediane();
    if (reglerVide) {
      if (reglageValide(lissee, pleine)) {
        vide = lissee;
        refus = 0;
      } else {
        refus = DUREE_REFUS;
      }
    }
    if (reglerPleine) {
      if (reglageValide(vide, lissee)) {
        pleine = lissee;
        refus = 0;
      } else {
        refus = DUREE_REFUS;
      }
    }
    pourcent = niveau(lissee);
    bool avant = basse;
    basse = estBasse(pourcent);
    if (basse && !avant) {
      tone(SPEAKER, 880, 200);
    }
  }

  bool alerte = basse && !absent;
  afficher(pourcent, alerte);

  if (anneau.isConnected()) {
    int nombre = ledAllumees(pourcent, alerte);
    String nouvelle = String(nombre) + " " + alerte;
    tours++;
    if (nouvelle != image || tours >= RAPPEL) {
      image = nouvelle;
      tours = 0;
      dessinerAnneau(nombre, alerte);
    }
  } else {
    image = "";  // à redessiner quand l'anneau revient
  }
  if (refus > 0) {
    refus--;
  }
  delay(200);
}
