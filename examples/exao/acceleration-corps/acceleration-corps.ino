// ExAO : mesurer l'accélération que subit le corps (saut, marche, danse, ascenseur).
//
// D'après la fiche Mesurer l'accélération du corps du projet The Dexter Lab (Wiki@LAB),
// CC BY-SA 4.0.
//
// Tenir la carte contre soi (à la main, dans une poche, attachée à un bras ou à une
// jambe), puis appuyer sur A : la mesure commence aussitôt et dure 2 secondes (DUREE_S),
// 50 fois par seconde. Bouger pendant ce temps. Les mesures sont gardées en mémoire, puis
// écrites d'un coup dans le fichier ; l'écran montre l'avancement, et l'écriture dure plus
// longtemps que la mesure. L'écran donne ensuite la plus grande valeur de la norme, en g.
// A lance une autre série. Un appui sur A pendant la mesure (« A sans effet » à l'écran)
// ou pendant l'écriture ne compte pas : la carte peut être serrée sans arrêter la série.
//
// Ce que dit la mesure : 1 g est l'effet de la pesanteur. Immobile, la carte affiche
// environ 1 g dans toutes les positions ; en chute libre, environ 0 g ; à la réception
// d'un saut, plus de 1 g. La norme est la racine carrée de ax² + ay² + az² : elle ne
// dépend pas de la façon de tenir la carte.
//
// Limite du capteur : chaque axe est réglé pour mesurer de -8 g à +8 g. Au-delà, la valeur
// reste bloquée. Si un axe atteint cette limite (LIMITE_G), l'écran affiche
// « limite 8 g ! » : le vrai maximum est peut-être plus grand, et il faut un mouvement
// moins brusque. Un choc très bref peut aussi tomber entre deux mesures.
//
// Si le capteur n'a pas répondu à chaque fois, l'écran affiche par exemple
// « manque 25/100 » (25 mesures perdues sur 100) à la place de « maximum » : ces lignes ne
// sont pas dans le fichier, et le vrai maximum a pu tomber dans un trou ; refaire la
// série. Aucune réponse : « pas de mesure », rien n'est écrit.
//
// Le fichier du disque USB de la carte, ACCEL.CSV, et la console série reçoivent
// temps_ms;ax_g;ay_g;az_g;norme_g. Le temps repart de 0 à chaque série : c'est ce qui
// sépare deux séries dans le fichier. Une série par fichier donne une courbe plus simple à
// tracer : pour repartir d'un fichier vide, tenir le bouton B pendant le démarrage
// jusqu'au message « Effacement ». La puce de la carte ne garde qu'un seul fichier,
// partagé avec les autres programmes : si un autre fichier est là, l'écran le dit (B
// l'efface, A continue sans fichier). Pour voir le fichier sur le lecteur STEAMI,
// débrancher le câble USB, et aussi la batterie si elle est branchée, puis rebrancher (le
// bouton Reset ne suffit pas).
//
// Le fichier est limité à 16 000 octets, toutes séries cumulées. Une série de 2 secondes
// en prend 2 400 à 2 900 selon les signes : 6 séries tiennent le plus souvent, 5 dans tous
// les cas en partant d'un fichier vide. Une série plus longue (DUREE_S) laisse moins de
// séries par fichier. Quand il est plein, l'écran affiche « fichier plein », la dernière
// série est coupée ou absente du fichier, et rien n'est réessayé : copier le fichier, puis
// l'effacer avec B au démarrage. Les mesures restent affichées sur la console.
//
// Sans fichier (pas de disque, écriture refusée, ou choix « sans fichier »), l'écran
// affiche « sans fichier » et le résultat reste visible, avec les mesures sur la console ;
// « incomplet » dit que l'écriture s'est arrêtée en route. La série suivante essaie de
// nouveau d'écrire, sauf si le fichier est plein.
//
// Matériel : la carte seule (accéléromètre, bouton A, écran, disque USB), sur toutes les
// révisions. Une batterie évite d'être gêné par le câble.
//
// Fichiers à garder ensemble : releve.h et releve.cpp doivent rester dans le dossier du
// croquis, à côté de acceleration-corps.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/acceleration-corps de micropython-steami-sample. Le
// fichier d'un langage se continue dans l'autre.

#include <SteamiAccelerometer.h>
#include <SteamiButtons.h>
#include <SteamiScreen.h>

#include "releve.h"

const int DUREE_S = 2;
const int CADENCE_HZ = 50;
const float LIMITE_G = 7.9;  // un axe qui l'atteint est au bout de son étendue de mesure (8 g)
const uint32_t PAUSE_MS = 20;

const int TOTAL = DUREE_S * CADENCE_HZ;

const char* const DEMARRER = "A : démarrer";

SteamiScreen ecran;
SteamiButtons boutons;
SteamiAccelerometer accelerometre;
Recorder releve(ecran, boutons);

// La série, remplie pendant la mesure et écrite ensuite.
int temps[TOTAL];  // en ms
float ax[TOTAL];   // en g ; NAN si le capteur n'a pas répondu
float ay[TOTAL];
float az[TOTAL];

// La longueur du vecteur (x, y, z).
float norme(float x, float y, float z) { return sqrtf(x * x + y * y + z * z); }

// La plus grande norme de la série, ou NAN sans aucune valeur.
float plusGrandeNorme() {
  float maximum = NAN;
  for (int k = 0; k < TOTAL; k++) {
    float n = norme(ax[k], ay[k], az[k]);
    if (!isnan(n) && !(maximum >= n)) {  // vrai aussi quand le maximum est encore NAN
      maximum = n;
    }
  }
  return maximum;
}

// Un axe a-t-il atteint le bout de son étendue de mesure ?
bool limiteAtteinte() {
  for (int k = 0; k < TOTAL; k++) {
    if (fabsf(ax[k]) >= LIMITE_G || fabsf(ay[k]) >= LIMITE_G || fabsf(az[k]) >= LIMITE_G) {
      return true;
    }
  }
  return false;
}

int compterValables() {
  int valables = 0;
  for (int k = 0; k < TOTAL; k++) {
    if (!isnan(ax[k])) {
      valables++;
    }
  }
  return valables;
}

// Remplit les tableaux, à la cadence demandée : un retard ne décale pas les mesures
// suivantes.
void mesurer() {
  uint32_t debut = millis();
  for (int k = 0; k < TOTAL; k++) {
    uint32_t prevu = k * 1000 / CADENCE_HZ;
    uint32_t ecoule = millis() - debut;
    if (ecoule < prevu) {
      delay(prevu - ecoule);
    }
    temps[k] = millis() - debut;
    SteamiVector g = accelerometre.read();
    ax[k] = g.x;
    ay[k] = g.y;
    az[k] = g.z;
  }
}

void ecrireLigne(int k, char* ligne, size_t taille) {
  char x[16];
  char y[16];
  char z[16];
  char n[16];
  formatNumber(ax[k], 2, x);
  formatNumber(ay[k], 2, y);
  formatNumber(az[k], 2, z);
  formatNumber(norme(ax[k], ay[k], az[k]), 2, n);
  snprintf(ligne, taille, "%d;%s;%s;%s;%s", temps[k], x, y, z, n);
}

void afficher(const char* valeur, const char* unite, const char* detail1,
              const char* detail2 = nullptr, const char* detail3 = nullptr) {
  ecran.clear();
  ecran.title("Accélération");
  ecran.value(valeur, unite);
  ecran.subtitle(detail1, detail2, detail3);
  ecran.show();
}

void serie() {
  afficher("...", nullptr, "Mesure...", "A sans effet");
  mesurer();
  float maximum = plusGrandeNorme();
  if (isnan(maximum)) {
    afficher("--", nullptr, "pas de mesure", DEMARRER);
    return;
  }
  int valables = compterValables();
  releve.retry();  // après une écriture refusée : un nouvel essai par série
  int ecrites = releve.recordAll(TOTAL, ecrireLigne);

  const char* details[3] = {};
  int nombre = 0;
  char manque[24];
  if (releve.full()) {
    details[nombre++] = "fichier plein";
  } else if (ecrites < valables) {
    details[nombre++] = ecrites > 0 ? "incomplet" : "sans fichier";
  }
  if (valables < TOTAL) {
    snprintf(manque, sizeof(manque), "manque %d/%d", TOTAL - valables, TOTAL);
    details[nombre++] = manque;
  }
  if (nombre == 0) {
    details[nombre++] = "maximum";
  }
  if (limiteAtteinte()) {
    details[nombre++] = "limite 8 g !";
  }
  if (nombre < 3) {  // l'écran n'a que trois lignes
    details[nombre++] = DEMARRER;
  }
  char texte[16];
  afficher(formatNumber(maximum, 2, texte), "g", details[0], details[1], details[2]);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  accelerometre.begin();
  releve.begin("ACCEL", "temps_ms;ax_g;ay_g;az_g;norme_g");
  boutons.wasPressed(SteamiButton::A);  // un appui pendant le démarrage ne compte pas
  if (releve.ready()) {
    afficher("--", nullptr, DEMARRER);
  } else {
    afficher("--", nullptr, releve.full() ? "fichier plein" : "sans fichier", DEMARRER);
  }
}

void loop() {
  if (boutons.wasPressed(SteamiButton::A)) {
    serie();
    boutons.wasPressed(SteamiButton::A);  // un appui pendant la série ne compte pas
  }
  delay(PAUSE_MS);
}
