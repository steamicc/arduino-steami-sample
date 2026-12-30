// ExAO : mesurer la période des oscillations d'une masse accrochée à un ressort.
//
// La masse monte et descend devant le capteur de distance de la carte. L'écran donne à
// la fin la période : la durée d'un aller-retour.
//
// Montage : fixer le ressort à un support, la masse en bas. Placer la carte à plat de
// 10 cm à 1 m au-dessous, capteur vers le haut (la protéger d'une chute), ou au-dessus,
// capteur vers le bas. Un carton clair et léger fixé à la masse, face à la carte, aide le
// capteur à la voir.
//
// Écarter la masse vers le bas de 3 cm ou plus et la tenir, appuyer sur A, puis la lâcher
// aussitôt, sans la pousser de côté (à deux si besoin). La mesure dure 10 secondes
// (DUREE_S) ; A l'arrête plus tôt. Lâcher raté ou masse rattrapée : la période peut être
// fausse, appuyer sur A et refaire. Faire plusieurs séries : les chiffres qui changent ne
// sont pas sûrs.
//
// Calcul : le programme repère les passages de la masse à sa distance moyenne, toujours
// dans le même sens, et divise la durée du premier au dernier par le nombre de périodes.
// Il garde la plus longue suite régulière, de 3 périodes au moins, et convient à des
// périodes de 0,3 à 2 secondes.
//
// À calculer : la raideur, k = 4π²m / T², avec m en kilogrammes (tout ce qui est
// accroché), T en secondes et k en newtons par mètre.
//
// Les mesures (environ 26 par seconde) vont dans le fichier RESSORT.CSV du disque USB de
// la carte et sur la console série : temps_ms;distance_mm. Le temps repart de 0 à chaque
// série ; 6 séries complètes tiennent dans le fichier. L'écriture dure plus longtemps que
// la mesure, et A ne répond pas pendant ce temps. La carte ne garde qu'un seul fichier :
// si celui d'un autre programme est là, B l'efface, A continue sans fichier. Tenir B au
// démarrage jusqu'au message « Effacement » pour repartir de zéro. Pour voir le fichier
// sur le lecteur STEAMI, débrancher le câble USB et la batterie, puis rebrancher.
//
// Matériel : un ressort, un support, des masses, une balance, un carton clair ; la carte,
// toutes révisions.
//
// Fichiers à garder ensemble : releve.h, releve.cpp, distance_rapide.h et
// distance_rapide.cpp doivent rester dans le dossier du croquis, à côté de ressort.ino ;
// sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/ressort de micropython-steami-sample. Le fichier
// d'un langage se continue dans l'autre.

#include <SteamiButtons.h>
#include <SteamiScreen.h>

#include <algorithm>

#include "distance_rapide.h"
#include "releve.h"

const int DUREE_S = 10;
const int PERIODES_MIN = 3;
const int AMPLITUDE_MIN_MM = 15;  // en dessous, le bruit ressemblerait à une oscillation
// Un passage ne compte que si la masse s'écarte d'au moins HYSTERESIS_MM et de cette part
// de l'amplitude, des deux côtés de la moyenne.
const double HYSTERESIS_MM = 5;
const double HYSTERESIS = 0.15;
const double IRREGULIER = 1.5;  // rapport entre deux durées : au-delà, un passage a été manqué
const double ECART_MAX = 0.08;  // écart à la médiane : au-delà, une période du bout est retirée
const int TROU_MAX_MS = 200;    // sans voir la masse plus longtemps, la suite est coupée
const int PERDUES_MAX = 10;     // en % : au-delà, l'écran donne les mesures perdues
const int MESURES_MIN = 10;
const int MESURES_MAX = DUREE_S * 40;  // place réservée, plus que ne donne le capteur
const uint32_t ECART_MIN_MS = 30;      // le capteur ne répond jamais aussi vite deux fois de
                                       // suite, sauf en erreur
const uint32_t ATTENTE_MAX_MS = 1000;  // ni aussi tard, sauf s'il ne mesure plus
const uint32_t PAUSE_MS = 10;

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

double passages[MESURES_MAX];  // instants des passages, en ms
double durees[MESURES_MAX];    // des périodes, pour en chercher la médiane

// Un instant (ms) et une distance (mm) moyens ; valide est faux sans aucune mesure.
struct Point {
  bool valide;
  double instant;
  double distance;
};

// Des passages qui se suivent dans le tableau passages, à partir de debut.
struct Suite {
  int debut;
  int nombre;
};

// nombre vaut 0 sans période sûre.
struct Periode {
  double duree;  // en ms
  int nombre;    // de périodes comptées
};

// Ce qui s'est passé pendant la mesure.
struct Mesure {
  int nombre;     // mesures gardées
  int perdues;    // mesures sans distance
  uint32_t trou;  // plus long moment sans mesure, en ms
  bool muet;      // le capteur a cessé de répondre
};

// Médiane de la valeur i et de ses deux voisines : une mesure fausse isolée disparaît.
int lisser(const int* valeurs, int i) {
  int a = valeurs[i - 1];
  int b = valeurs[i];
  int c = valeurs[i + 1];
  return max(min(a, b), min(max(a, b), c));
}

// La moyenne des mesures faites entre deux instants, en ms.
Point moyenne(const int* ts, const int* ds, int n, double debut, double fin) {
  int nombre = 0;
  int sommeTemps = 0;
  int sommeDistances = 0;
  for (int i = 1; i < n - 1; i++) {
    if (debut <= ts[i] && ts[i] <= fin) {
      nombre++;
      sommeTemps += ts[i];
      sommeDistances += lisser(ds, i);
    }
  }
  if (nombre == 0) {
    return {false, 0, 0};
  }
  return {true, (double)sommeTemps / nombre, (double)sommeDistances / nombre};
}

// Retire aux deux bouts les périodes différentes des autres : la masse tirée à la main.
Suite ebouter(Suite suite) {
  const double* p = passages + suite.debut;
  int nombre = suite.nombre - 1;
  for (int i = 0; i < nombre; i++) {
    durees[i] = p[i + 1] - p[i];
  }
  std::sort(durees, durees + nombre);
  double mediane = durees[nombre / 2];
  int premier = 0;
  int dernier = nombre;
  while (fabs(p[premier + 1] - p[premier] - mediane) > ECART_MAX * mediane) {
    premier++;
  }
  while (fabs(p[dernier] - p[dernier - 1] - mediane) > ECART_MAX * mediane) {
    dernier--;
  }
  return {suite.debut + premier, dernier - premier + 1};
}

// De combien la mesure i s'écarte de la moyenne : la droite qui passe par milieu, avec
// cette pente.
double ecart(const int* ts, const int* ds, int i, Point milieu, double pente) {
  return lisser(ds, i) - milieu.distance - pente * (ts[i] - milieu.instant);
}

// Cherche les passages à la moyenne, et rend leur plus longue suite régulière.
Suite compter(const int* ts, const int* ds, int n, Point milieu, double pente) {
  double avant = ecart(ts, ds, 1, milieu, pente);
  double plusGrand = avant;
  double plusPetit = avant;
  for (int i = 2; i < n - 1; i++) {
    double e = ecart(ts, ds, i, milieu, pente);
    plusGrand = max(plusGrand, e);
    plusPetit = min(plusPetit, e);
  }
  double amplitude = (plusGrand - plusPetit) / 2;
  if (amplitude < AMPLITUDE_MIN_MM) {
    return {0, 0};
  }
  double seuil = max(HYSTERESIS_MM, HYSTERESIS * amplitude);
  int total = 0;  // passages confirmés, toutes suites réunies
  Suite suite = {0, 0};
  Suite meilleure = {0, 0};
  double courte = 0;   // la plus courte durée entre deux passages ; 0 : aucune
  double instant = 0;  // du passage vu, pas encore confirmé
  bool vu = false;
  bool arme = true;  // la masse est allée assez loin de l'autre côté depuis le passage précédent
  for (int i = 2; i < n - 1; i++) {
    double e = ecart(ts, ds, i, milieu, pente);
    if (ts[i] - ts[i - 1] > TROU_MAX_MS) {
      suite = {total, 0};
      vu = false;
      arme = false;
    }
    if (e <= -seuil) {
      arme = true;
      vu = false;
    } else if (arme && !vu && avant < 0 && e >= 0) {
      instant = ts[i - 1] + (ts[i] - ts[i - 1]) * -avant / (e - avant);
      vu = true;
    }
    avant = e;
    if (!vu || e < seuil) {
      continue;
    }
    // Passage confirmé.
    if (suite.nombre > 0) {
      double duree = instant - passages[total - 1];
      courte = courte > 0 ? min(courte, duree) : duree;
      if (suite.nombre > 1) {
        double reference = passages[suite.debut + 1] - passages[suite.debut];
        if (duree <= reference / IRREGULIER || duree >= reference * IRREGULIER) {
          suite = {total - 1, 1};
        }
      }
    }
    passages[total++] = instant;
    suite.nombre++;
    if (suite.nombre > meilleure.nombre) {
      meilleure = suite;
    }
    vu = false;
    arme = false;
  }
  int nombre = meilleure.nombre - 1;
  if (nombre < 1) {
    return {0, 0};
  }
  double etendue = passages[meilleure.debut + nombre] - passages[meilleure.debut];
  if (etendue / nombre > courte * IRREGULIER) {
    return {0, 0};  // la meilleure suite elle-même manque des passages
  }
  return ebouter(meilleure);
}

// Le milieu des oscillations, sur une période et demie : deux périodes entières décalées
// de moitié, pour que l'effet de l'amortissement s'annule presque.
Point palier(const int* ts, const int* ds, int n, double debut, double duree) {
  Point a = moyenne(ts, ds, n, debut, debut + duree);
  Point b = moyenne(ts, ds, n, debut + duree / 2, debut + duree * 1.5);
  if (!a.valide || !b.valide) {
    return {false, 0, 0};
  }
  return {true, (a.instant + b.instant) / 2, (a.distance + b.distance) / 2};
}

// La période des n premières mesures.
Periode periode(const int* ts, const int* ds, int n) {
  if (n < MESURES_MIN) {
    return {0, 0};
  }
  Periode resultat = {0, 0};
  Point milieu = moyenne(ts, ds, n, 0, ts[n - 1]);
  double pente = 0;
  for (int tour = 0; tour < 3; tour++) {  // d'abord sans dérive, puis deux fois avec
    Suite suite = compter(ts, ds, n, milieu, pente);
    int nombre = suite.nombre - 1;
    if (nombre < PERIODES_MIN) {
      return {0, 0};  // même après coup : du bruit, plutôt que des oscillations
    }
    double premier = passages[suite.debut];
    double dernier = passages[suite.debut + nombre];
    double duree = (dernier - premier) / nombre;
    resultat = {duree, nombre};
    // La dérive, dans cette suite seulement : ailleurs, la masse est peut-être tenue à la
    // main.
    milieu = palier(ts, ds, n, premier, duree);
    Point apres = palier(ts, ds, n, dernier - duree * 1.5, duree);
    if (!milieu.valide || !apres.valide) {
      break;
    }
    pente = (apres.distance - milieu.distance) / (apres.instant - milieu.instant);
  }
  return resultat;
}

// 14 caractères au plus par ligne de détail, 13 sur la dernière (écran de 128 px).
void afficher(const char* valeur, const char* unite, const char* detail1,
              const char* detail2 = nullptr, const char* detail3 = nullptr) {
  ecran.clear();
  ecran.title("Ressort");
  ecran.value(valeur, unite);
  ecran.subtitle(detail1, detail2, detail3);
  ecran.show();
}

// Remplit temps et distances. Ni écran ni fichier pendant la mesure : ils la
// retarderaient.
Mesure mesurer() {
  int n = 0;
  int perdues = 0;
  uint32_t trou = 0;
  bool muet = false;
  distance.lire();  // à jeter : elle peut dater d'avant l'appui
  uint32_t debut = millis();
  uint32_t vue = debut;        // instant de la dernière mesure
  uint32_t comptee = debut;    // de la dernière mesure perdue comptée
  uint32_t signe = debut;      // du dernier signe du capteur
  uint32_t precedent = debut;  // de la dernière lecture
  while (n < MESURES_MAX) {
    int mm = distance.lire();  // attend la mesure suivante
    uint32_t instant = millis();
    uint32_t attente = instant - precedent;
    precedent = instant;
    muet = mm <= 0 && attente > ATTENTE_MAX_MS;
    if (muet || instant - debut >= DUREE_S * 1000UL) {
      break;
    }
    if (mm > 0) {
      trou = max(trou, instant - vue);
      vue = comptee = signe = instant;
      temps[n] = instant - debut;
      distances[n] = mm;
      n++;
    } else {
      if (instant - comptee >= ECART_MIN_MS) {
        comptee = instant;
        perdues++;
      }
      // Rien en vue : la réponse arrive au rythme des mesures. Capteur muet : tout de
      // suite.
      if (attente >= ECART_MIN_MS) {
        signe = instant;
      }
      muet = instant - signe > TROU_MAX_MS;
      if (muet) {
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
  return {n, perdues, trou, muet};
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
  bool muet = mesure.muet;
  bool perdue = mesure.trou > TROU_MAX_MS;
  if (muet || perdue) {
    // Le régler de nouveau dit s'il répond, et le remet en marche s'il s'est arrêté.
    muet = !distance.regler() || muet;
    rapide = !muet;
  }
  const char* fichier = n >= MESURES_MIN ? enregistrer(n) : nullptr;
  Periode trouvee = periode(temps, distances, n);

  const char* details[5] = {};  // l'écran montre les trois premiers
  int nombre = 0;
  char periodes[24];
  if (trouvee.nombre > 0) {
    if (muet) {
      details[nombre++] = PAS_DE_CAPTEUR;
    }
    snprintf(periodes, sizeof(periodes), "%d périodes", trouvee.nombre);
    details[nombre++] = periodes;
  } else if (muet) {
    details[nombre++] = PAS_DE_CAPTEUR;
  } else if (perdue) {
    details[nombre++] = "Masse perdue";
  } else if (n < MESURES_MIN) {
    details[nombre++] = "Série courte";
  } else {
    details[nombre++] = "Pas assez";
    details[nombre++] = "d'oscillations";
  }

  char texte[16] = "--";
  char ligne[96];
  char reponse[48];
  snprintf(reponse, sizeof(reponse), "%s%s%s", details[0], nombre > 1 ? " " : "",
           nombre > 1 ? details[1] : "");
  if (trouvee.nombre > 0) {
    formatNumber(trouvee.duree / 1000, 3, texte);
    snprintf(ligne, sizeof(ligne), "Période : %s s, %s", texte, reponse);
    Serial.println(ligne);
  } else {
    Serial.println(reponse);
  }

  if (fichier != nullptr) {
    details[nombre++] = fichier;
  }
  char perdues[24];
  if (!muet && mesure.perdues * 100 > PERDUES_MAX * (n + mesure.perdues)) {
    snprintf(perdues, sizeof(perdues), "%d perdues", mesure.perdues);
    details[nombre++] = perdues;
  }
  if (nombre < 3) {
    details[nombre++] = DEMARRER;
  }
  afficher(texte, trouvee.nombre > 0 ? "s" : nullptr, details[0], details[1], details[2]);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  releve.begin("RESSORT", "temps_ms;distance_mm");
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
