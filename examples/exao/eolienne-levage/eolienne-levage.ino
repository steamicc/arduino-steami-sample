// ExAO : mesurer la puissance d'une éolienne qui soulève une masse.
//
// D'après la fiche Construire une machine éolienne à 50 g du projet The Dexter Lab
// (Wiki@LAB), CC BY-SA 4.0.
//
// L'éolienne enroule un fil et soulève une masse. Le capteur de distance de la carte suit
// la hauteur de la masse, un module Jacdac Magnet Sensor compte les tours de l'axe. À la
// fin de la montée, l'écran donne la puissance mécanique utile :
// puissance = masse × 9,81 × hauteur / durée.
//
// Régler d'abord MASSE_KG, en tête du programme : tout ce qui est soulevé, pesé ensemble.
// Le bouton A lance un essai : ne pas toucher la masse pendant « Ne pas bouger »
// (hauteur 0), puis allumer le ventilateur à « Lancer le vent ». L'essai s'arrête seul
// quand la hauteur ne change plus pendant 2 s, ou après 60 s ; A l'abandonne. L'écran dit
// « À recommencer » si le départ n'a pas été vu ou si la masse est redescendue. L'attente
// du vent et l'arrêt ne comptent pas dans la durée.
//
// Montage : la carte immobile sous la masse, capteur de distance vers le haut, ou
// au-dessus, vers le bas ; la protéger d'une chute. Fixer à une petite masse un carton
// clair et plat, face au capteur, et garder le fil et les mains hors de sa vue. Coller un
// aimant sur l'axe, le Magnet Sensor juste à côté.
//
// À la fin de l'essai, les mesures vont dans le fichier LEVAGE.CSV du disque USB de la
// carte et sur la console série (115200 bauds) : temps_ms;hauteur_mm;tours. La carte ne
// garde qu'un seul fichier : si celui d'un autre programme est là, B l'efface, A continue
// sans fichier. Tenir B au démarrage jusqu'au message « Effacement » pour repartir de
// zéro. Pour voir le fichier sur le lecteur STEAMI, débrancher le câble USB et la
// batterie, puis rebrancher. Il est plein après une vingtaine d'essais courts.
//
// Viser une montée de plusieurs secondes, à plus de 1 centimètre par seconde. Si la durée
// affichée dépasse la montée observée, mieux fixer le carton.
//
// Deux passages de l'aimant pendant le dessin de l'écran ne comptent que pour un : au-delà
// d'une dizaine de tours par seconde (à vérifier sur la carte), le nombre de tours peut
// être trop bas. La puissance n'en dépend pas.
//
// Matériel : une éolienne qui enroule un fil, une masse (50 g dans la fiche d'origine),
// un ventilateur, un carton clair, un aimant et le module Magnet Sensor du kit Jacdac A
// de KittenBot, branché sur le connecteur Jacdac de la carte.
//
// Fichiers à garder ensemble : releve.h et releve.cpp doivent rester dans le dossier du
// croquis, à côté de eolienne-levage.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/eolienne-levage de micropython-steami-sample. Le
// fichier d'un langage se continue dans l'autre.

#include <SteamiBoard.h>
#include <SteamiButtons.h>
#include <SteamiDistance.h>
#include <SteamiJacdac.h>
#include <SteamiScreen.h>

#include "releve.h"

const float MASSE_KG = 0.05;  // tout ce qui est soulevé : masse, crochet, carton
const float PESANTEUR = 9.81;
const int SEUIL_DEPART_MM = 30;  // la montée a commencé (garder plus de 2 fois TOLERANCE_MM)
const int TOLERANCE_MM = 10;     // la hauteur « ne change plus » si elle varie de moins que cela...
const int IMMOBILE_MS = 2000;    // ... pendant cette durée
const int REPOS_MS = 1000;       // avant la montée, un arrêt de cette durée est le nouveau départ
const int MESURES_MONTEE = 3;    // une montée plus courte n'a pas de durée exploitable
const int DUREE_MAX_S = 60;
const int MESURES_MAX = DUREE_MAX_S * 12;  // place réservée, plus que ne donne le capteur
const int MESURES_ZERO = 5;                // mesures pour la hauteur 0
const uint32_t ATTENTE_ZERO_MS = 4000;
const uint32_t ATTENTE_CAPTEUR_MS = 500;
const int AFFICHAGE_MS = 500;
const uint32_t PAUSE_MS = 2;

const char TITRE[] = "Levage éolien";
const char DEMARRER[] = "A : démarrer";

SteamiScreen ecran;
SteamiButtons boutons;
SteamiDistance distance;
JacdacMagnetSensor aimant;
Recorder releve(ecran, boutons);

// Les mesures de l'essai
int temps[MESURES_MAX];     // en ms depuis « Lancer le vent »
int hauteurs[MESURES_MAX];  // en mm
int tours[MESURES_MAX];     // -1 : Magnet Sensor débranché
int nombre = 0;
bool monte = false;     // la montée a commencé
bool immobile = false;  // la masse s'est arrêtée

uint32_t derniereLecture = 0;  // du capteur de distance

// Puissance en mW ; des millimètres par milliseconde sont des mètres par seconde.
float puissanceMw(float masseKg, int hauteurMm, int dureeMs) {
  return masseKg * PESANTEUR * hauteurMm / dureeMs * 1000;
}

// Médiane de la valeur i et de ses voisines : une mesure fausse isolée disparaît.
int lisser(const int* valeurs, int i, int n) {
  if (i == 0 || i >= n - 1) {
    return valeurs[i];
  }
  int a = valeurs[i - 1];
  int b = valeurs[i];
  int c = valeurs[i + 1];
  return max(min(a, b), min(max(a, b), c));
}

// Médiane de n valeurs, sans les déplacer : celle qui a la moitié des autres avant elle.
int mediane(const int* valeurs, int n) {
  for (int i = 0; i < n; i++) {
    int plusPetites = 0;
    int egales = 0;
    for (int j = 0; j < n; j++) {
      if (valeurs[j] < valeurs[i]) {
        plusPetites++;
      } else if (valeurs[j] == valeurs[i]) {
        egales++;
      }
    }
    if (plusPetites <= n / 2 && n / 2 < plusPetites + egales) {
      return valeurs[i];
    }
  }
  return 0;  // aucune valeur
}

// Indice à partir duquel les n premières valeurs ne changent plus, jusqu'à la dernière.
int debutImmobile(const int* valeurs, int n) {
  int debut = n - 1;
  int mini = valeurs[debut];
  int maxi = mini;
  while (debut > 0) {
    int valeur = lisser(valeurs, debut - 1, n);
    mini = min(mini, valeur);
    maxi = max(maxi, valeur);
    if (maxi - mini > TOLERANCE_MM) {
      break;
    }
    debut--;
  }
  return debut;
}

// Compte la montée en positif, que la distance ait augmenté ou diminué.
void orienter(int* valeurs, int n) {
  int extreme = 0;
  for (int i = 1; i < n - 1; i++) {
    int valeur = lisser(valeurs, i, n);
    if (abs(valeur) > abs(extreme)) {
      extreme = valeur;
    }
  }
  if (extreme < 0) {
    for (int i = 0; i < n; i++) {
      valeurs[i] = -valeurs[i];
    }
  }
}

// Indice du début de l'arrêt de REPOS_MS qui finit à la mesure dernier, ou -1 si la masse
// bougeait.
int debutRepos(const int* instants, const int* valeurs, int dernier, int n) {
  int i = dernier;
  int mini = lisser(valeurs, i, n);
  int maxi = mini;
  while (instants[dernier] - instants[i] < REPOS_MS) {
    if (i == 0) {
      return -1;
    }
    i--;
    int valeur = lisser(valeurs, i, n);
    mini = min(mini, valeur);
    maxi = max(maxi, valeur);
    if (maxi - mini > TOLERANCE_MM) {
      return -1;
    }
  }
  return i;
}

// Hauteur du dernier repos avant la montée : la masse a pu se décaler depuis la hauteur 0.
// Un arrêt plus haut que SEUIL_DEPART_MM fait partie de la montée, sauf s'il date du début.
int hauteurRepos(const int* instants, const int* valeurs, int fin, int n) {
  for (int dernier = fin - 1; dernier > 1; dernier--) {
    int i = debutRepos(instants, valeurs, dernier, n);
    if (i >= 0) {
      int niveau = mediane(valeurs + i, dernier + 1 - i);
      if (niveau <= SEUIL_DEPART_MM || i == 0) {
        return niveau;
      }
    }
  }
  return 0;  // montée partie tout de suite : le repos est celui de « Ne pas bouger »
}

// Trouve les indices du début et de la fin de la montée ; rend faux si elle ne permet pas
// le calcul.
bool bornes(const int* instants, const int* valeurs, int n, int& debut, int& fin) {
  fin = debutImmobile(valeurs, n);
  if (fin == 0) {
    return false;
  }
  int repos = hauteurRepos(instants, valeurs, fin, n);
  int arrivee = lisser(valeurs, fin, n);
  if (arrivee - repos < SEUIL_DEPART_MM) {
    return false;  // la masse est revenue au repos, ou plus bas
  }
  debut = fin;
  while (lisser(valeurs, debut, n) > repos + TOLERANCE_MM) {
    if (debut == 0) {
      return false;  // la masse avait déjà bougé à la première mesure
    }
    debut--;
    if (lisser(valeurs, debut, n) - arrivee > SEUIL_DEPART_MM) {
      return false;  // la masse est redescendue avant de s'arrêter
    }
  }
  return fin - debut >= MESURES_MONTEE;  // sinon trop court : main retirée, carton poussé
}

// 14 caractères au plus par ligne de détail, 13 sur la dernière (écran de 128 px).
void afficher(const char* valeur, const char* detail1, const char* detail2 = nullptr,
              const char* unite = nullptr) {
  ecran.clear();
  ecran.title(TITRE);
  ecran.value(valeur, unite);
  ecran.subtitle(detail1, detail2);
  ecran.show();
}

// Dit pourquoi l'essai s'arrête ; rend toujours faux.
bool abandonner(const char* message, const char* detail = DEMARRER) {
  Serial.println(message);
  afficher("--", message, detail);
  return false;
}

// Lit la distance en mm (-1 : rien en vue) ; rend faux si la mesure suivante n'est pas prête.
// distance.read() seul attendrait la mesure, et deux tours rapides pendant cette attente
// ne compteraient que pour un.
bool lireDistance(int& mm) {
  SteamiVL53L1X* puce = Steami.vl53l1x();  // pour savoir si une mesure est prête
  bool prete = puce != nullptr && puce->dataReady();
  if (!prete && millis() - derniereLecture < ATTENTE_CAPTEUR_MS) {
    return false;
  }
  mm = distance.read();
  derniereLecture = millis();
  return true;
}

// Mesure la distance de départ (médiane de quelques mesures) ; rend faux après avoir dit
// pourquoi c'est impossible.
bool mesurerZero(int& zero) {
  afficher("...", "Ne pas bouger", "A : arrêter");
  uint32_t depart = millis();
  int mm;
  lireDistance(mm);  // la première mesure peut dater d'avant l'appui
  int mesures[MESURES_ZERO];
  int prises = 0;
  while (prises < MESURES_ZERO) {
    if (boutons.wasPressed(SteamiButton::A)) {
      return abandonner("Arrêté");
    }
    if (millis() - depart > ATTENTE_ZERO_MS) {
      return abandonner("Pas de cible");
    }
    if (lireDistance(mm) && mm > 0) {
      mesures[prises] = mm;
      prises++;
    }
    delay(PAUSE_MS);
  }
  zero = mediane(mesures, MESURES_ZERO);
  return true;
}

// Pendant l'essai : la hauteur, ou « -- » sans cible, et les tours.
void afficherMontee(bool enVue, int hauteur, int compte) {
  char texte[16] = "--";
  char detail[24] = "Lancer le vent";
  if (enVue) {
    snprintf(texte, sizeof(texte), "%d", hauteur);
  }
  if (monte && aimant.isConnected()) {
    snprintf(detail, sizeof(detail), "tours : %d", compte);
  } else if (monte) {
    strcpy(detail, "tours : --");
  }
  afficher(texte, detail, "A : arrêter", enVue ? "mm" : nullptr);
}

// Suit la montée et remplit les mesures de l'essai ; rend faux si A l'arrête.
bool suivre(int zero) {
  nombre = 0;
  monte = false;
  immobile = false;
  int compte = 0;
  bool enVue = false;
  int hauteur = 0;
  aimant.wasDetected();  // oublie les passages d'avant l'essai
  uint32_t depart = millis();
  int affiche = -AFFICHAGE_MS;  // le premier affichage est immédiat
  while (!immobile && nombre < MESURES_MAX) {
    int maintenant = millis() - depart;
    if (maintenant >= DUREE_MAX_S * 1000) {
      break;
    }
    if (boutons.wasPressed(SteamiButton::A)) {
      return abandonner("Arrêté");
    }
    if (aimant.wasDetected()) {
      compte++;
    }
    int mm;
    if (lireDistance(mm)) {
      enVue = mm > 0;
      if (enVue) {
        hauteur = abs(mm - zero);
        temps[nombre] = millis() - depart;
        hauteurs[nombre] = mm - zero;  // le sens de la montée n'est connu qu'à la fin
        tours[nombre] = aimant.isConnected() ? compte : -1;
        nombre++;
        if (!monte) {
          monte = nombre > 2 && abs(lisser(hauteurs, nombre - 2, nombre)) >= SEUIL_DEPART_MM;
        } else {
          immobile = temps[nombre - 1] - temps[debutImmobile(hauteurs, nombre)] >= IMMOBILE_MS;
        }
      }
    }
    if (maintenant - affiche >= AFFICHAGE_MS) {
      affiche = maintenant;
      afficherMontee(enVue, hauteur, compte);
    }
    delay(PAUSE_MS);
  }
  return true;
}

// Une ligne du fichier ; « nan » fait sauter celles sans Magnet Sensor (voir releve.h).
void ecrireLigne(int i, char* ligne, size_t taille) {
  if (tours[i] >= 0) {
    snprintf(ligne, taille, "%d;%d;%d", temps[i], hauteurs[i], tours[i]);
  } else {
    snprintf(ligne, taille, "%d;%d;nan", temps[i], hauteurs[i]);
  }
}

// Calcule et affiche la puissance. fichier : le problème du fichier, ou nullptr.
bool conclure(const char* fichier) {
  int debut;
  int fin;
  if (!bornes(temps, hauteurs, nombre, debut, fin)) {
    return abandonner("À recommencer", fichier != nullptr ? fichier : DEMARRER);
  }
  int hauteur = lisser(hauteurs, fin, nombre) - lisser(hauteurs, debut, nombre);
  int duree = temps[fin] - temps[debut];
  char puissance[16];
  char secondes[16];
  char resume[40];
  char detail[24];
  formatNumber(puissanceMw(MASSE_KG, hauteur, duree), 1, puissance);
  formatNumber(duree / 1000.0f, 1, secondes);
  snprintf(resume, sizeof(resume), "%d mm %s s", hauteur, secondes);
  snprintf(detail, sizeof(detail), "%d tours", tours[fin] - tours[debut]);
  for (int i = 0; i < nombre; i++) {
    if (tours[i] < 0) {
      strcpy(detail, "tours : --");
    }
  }
  char bilan[100];
  snprintf(bilan, sizeof(bilan), "Puissance : %s mW, %s, %s", puissance, resume, detail);
  Serial.println(bilan);
  afficher(puissance, resume, fichier != nullptr ? fichier : detail, "mW");
  return true;
}

// Un essai complet ; rend faux s'il ne donne pas de puissance.
bool essayer() {
  if (!aimant.isConnected()) {
    return abandonner("Magnet Sensor", "non branché");
  }
  int zero;
  if (!mesurerZero(zero) || !suivre(zero)) {
    return false;
  }
  if (!monte) {
    return abandonner("Pas de montée");
  }
  orienter(hauteurs, nombre);
  releve.recordAll(nombre, ecrireLigne);
  const char* fichier = nullptr;
  if (!releve.ready()) {
    fichier = releve.full() ? "fichier plein" : "sans fichier";
  }
  if (!immobile) {
    return abandonner("Durée max.", fichier != nullptr ? fichier : DEMARRER);
  }
  return conclure(fichier);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  releve.begin("LEVAGE", "temps_ms;hauteur_mm;tours");
  distance.begin();
  derniereLecture = millis();
  aimant.isConnected();  // cherche le module tout de suite (0,6 s)
  afficher("--", DEMARRER);
  boutons.wasPressed(SteamiButton::A);
}

void loop() {
  if (boutons.wasPressed(SteamiButton::A)) {
    essayer();
    boutons.wasPressed(SteamiButton::A);  // oublie un appui pendant l'écriture
  }
  delay(PAUSE_MS * 10);
}
