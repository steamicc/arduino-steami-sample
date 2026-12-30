// ExAO : relever le niveau sonore d'un lieu pendant des heures, ou comparer
// plusieurs lieux.
//
// D'après la fiche Mesurer le bruit dans la classe et la fiche Cartographier le
// son du quartier du projet SteamCity (Wiki@LAB), CC BY-SA 4.0.
//
// « Où et quand y a-t-il du bruit ? » Le microphone mesure le niveau de chaque
// seconde. Toutes les 5 minutes, le programme écrit une ligne : le niveau moyen et
// la seconde la plus forte. Aucun son n'est enregistré, seulement ces deux nombres.
//
// Le bouton A démarre le relevé, puis le met en pause et le reprend. Le bouton B
// passe au lieu suivant (1, 2, 3...) et recommence une période entière : une ligne
// ne mélange jamais deux lieux. Noter sur papier l'heure du départ et ce que chaque
// numéro désigne. La période interrompue par A ou par B n'est pas enregistrée.
//
// Pour changer de lieu, si la carte reste alimentée : A (pause), déplacer la carte,
// B, puis A. S'il faut la débrancher : A (pause), attendre qu'il n'y ait plus de
// ligne en attente, débrancher, déplacer. Au rallumage, l'écran affiche « Reprise »
// et un décompte de 30 secondes : appuyer seulement sur B, le relevé part seul dans
// le nouveau lieu à la fin du décompte. Un appui sur A arrêterait ce départ ; il
// faudrait alors appuyer encore sur A pour démarrer.
//
// L'écran montre le numéro du lieu, le niveau de la dernière seconde, la durée du
// relevé, et les lignes en attente quand le disque refuse une écriture. « micro
// muet » : le microphone ne répond pas, un nouvel essai a lieu toutes les
// 5 secondes. Une ligne garde ses deux cases vides quand moins de la moitié de la
// période a été mesurée ; au-dessus, le niveau vient des seules secondes mesurées.
// « Non enregistré » : pas de disque, ou choix « sans fichier » ; les mesures vont
// seulement sur la console.
//
// Fichier du disque USB, BRUIT.CSV : temps_s;reprise;lieu;niveau_db;max_db. temps_s
// compte les secondes depuis le départ, pauses comprises. Chaque départ (A, B
// pendant le relevé, reprise après une coupure) écrit aussitôt une ligne sans
// niveau : elle marque le départ et le numéro du lieu. niveau_db est la moyenne de
// l'énergie du son : 60 dB puis 80 dB, autant de temps, donnent 77 dB et non 70.
// Pour réunir plusieurs lignes, faire la même moyenne, pas celle des dB.
//
// Après une coupure de courant, le relevé continue seul au bout de 30 secondes, dans
// le lieu de la dernière ligne du fichier, et reprise augmente de 1. Un changement
// de lieu fait en pause est oublié si le courant est coupé avant l'appui sur A :
// vérifier le numéro pendant le décompte, B le corrige. La durée de la coupure n'est
// pas comptée : noter l'heure de la reprise.
//
// Durée : le fichier est limité à 16 000 octets, soit environ 60 heures à une ligne
// toutes les 5 minutes. PERIODE_S se règle en tête du programme : 10 pour des
// mesures courtes en plusieurs lieux (2 heures environ en tout). Ensuite l'écran
// garde « Fichier plein » : copier le fichier, puis tenir B pendant le démarrage,
// jusqu'au message « Effacement », pour repartir d'un fichier vide.
//
// Pour lire le fichier : A (pause), attendre qu'il n'y ait plus de ligne en attente,
// débrancher le câble USB, et aussi la batterie si elle est branchée, puis rebrancher
// (le bouton Reset ne suffit pas). Le fichier est sur le lecteur STEAMI. Appuyer sur
// A pendant le décompte pour que rien ne s'ajoute. La puce de la carte ne garde qu'un
// seul fichier, partagé avec les autres programmes : si un autre fichier est là,
// l'écran le dit (B l'efface, A continue sans fichier).
//
// Exactitude : des dB estimés, sans étalonnage. Comparer des lieux ou des moments
// mesurés avec la même carte ; ne pas comparer à un seuil réglementaire, qui se
// mesure en dB(A) avec un sonomètre. Le son qui arrive pendant l'écriture d'une ligne
// n'est compté qu'en partie.
//
// Matériel : la carte seule (microphone, écran, boutons A et B, disque USB), sur
// toutes les révisions, et une alimentation par USB pour un long relevé.
//
// Fichiers à garder ensemble : releve.h, releve.cpp, suivi.h et suivi.cpp doivent rester
// dans le dossier du croquis, à côté de niveau-sonore.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/niveau-sonore de micropython-steami-sample.
// Le fichier d'un langage se continue dans l'autre.

#include <SteamiButtons.h>
#include <SteamiMicrophone.h>
#include <SteamiScreen.h>

#include "suivi.h"

const uint32_t PERIODE_S = 300;    // une ligne toutes les 5 minutes ; 10 pour des mesures courtes
const uint32_t FENETRE_MS = 1000;  // un niveau par seconde
const uint32_t MUET_MS = 5000;     // sans niveau depuis ce temps : micro muet, nouvel essai
const uint32_t RAFRAICHIR_MS = 1000;
const uint32_t PAUSE_MS = 20;

SteamiScreen ecran;
SteamiButtons boutons;
SteamiMicrophone micro;
LongRecorder suivi(ecran, boutons);

int lieu = 1;
bool muet = false;
float niveau = NAN;     // de la dernière seconde
float energie = 0;      // somme des énergies de la période
uint32_t fenetres = 0;  // nombre de secondes mesurées dans la période
float lePlusFort = NAN;
uint32_t entendu = 0;  // dernier niveau reçu, ou dernier essai

bool parti = false;  // le relevé a déjà démarré
bool enMarche = false;

// Ce que montre l'écran : 14 caractères au plus par ligne du bas, 13 sur la dernière.
struct Page {
  char titre[16];
  char valeur[8];
  const char* unite;
  char etat[24];
  char fichier[24];
};
Page page;
uint32_t dessin = 0;  // heure du dernier dessin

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
}

void ecrireVide() {
  char ligne[24];
  snprintf(ligne, sizeof(ligne), "%d;nan;nan", lieu);
  suivi.record(ligne);
}

// Une ligne sans niveau, puis une période entière, sans aucun son d'avant.
void ecrireDepart() {
  suivi.restartPeriod();
  ecrireVide();
  micro.setWindow(FENETRE_MS);  // jette la seconde commencée avant
  micro.read();                 // et celle déjà finie
  nouvellePeriode();
}

void ecrireNiveau() {
  if (2 * fenetres * FENETRE_MS < PERIODE_S * 1000) {  // moins de la moitié : cases vides
    ecrireVide();
  } else {
    char moyenne[16];
    char maximum[16];
    char ligne[48];
    formatNumber(10 * log10f(energie / fenetres), 1, moyenne);
    formatNumber(lePlusFort, 1, maximum);
    snprintf(ligne, sizeof(ligne), "%d;%s;%s", lieu, moyenne, maximum);
    suivi.record(ligne);
  }
  nouvellePeriode();
}

// La durée du relevé, en 8 caractères au plus.
void ecrireDuree(char* texte, size_t taille) {
  unsigned long secondes = suivi.timeS();
  unsigned long minutes = secondes / 60;
  if (minutes >= 60) {
    snprintf(texte, taille, "%lu h %02lu", minutes / 60, minutes % 60);
  } else if (minutes > 0) {
    snprintf(texte, taille, "%lu min", minutes);
  } else {
    snprintf(texte, taille, "%lu s", secondes);
  }
}

void ecrireEtat(char* texte, size_t taille) {
  char duree[16];
  ecrireDuree(duree, sizeof(duree));
  if (suivi.resumeIn() > 0) {
    snprintf(texte, taille, "Reprise : %lu s", (unsigned long)suivi.resumeIn());
  } else if (enMarche) {
    snprintf(texte, taille, "%s", duree);
  } else if (parti) {
    snprintf(texte, taille, "Pause %s", duree);
  } else {
    snprintf(texte, taille, "A : démarrer");
  }
}

// L'écran de 128 px (V1a, V1b) coupe un titre ou une dernière ligne de plus de 13 caractères.
bool petitEcran() { return ecran.width() < 200; }

// Ce qu'il faut savoir du fichier.
void ecrireFichier(char* texte, size_t taille) {
  unsigned long perdues = suivi.lost();
  if (!suivi.ready()) {
    snprintf(texte, taille, petitEcran() ? "Sans fichier" : "Non enregistré");
  } else if (suivi.resumeIn() > 0) {
    snprintf(texte, taille, "A : attendre");
  } else if (suivi.waiting() > 0) {
    snprintf(texte, taille, "%d en attente", suivi.waiting());
  } else if (perdues > 0) {
    snprintf(texte, taille, "%lu perdue%s", perdues, perdues > 1 ? "s" : "");
  } else {
    texte[0] = '\0';
  }
}

// Redessine quand quelque chose change, et chaque seconde.
void afficher() {
  Page nouvelle = {};
  snprintf(nouvelle.titre, sizeof(nouvelle.titre), "Lieu %d", lieu);
  if (muet || isnan(niveau)) {
    strcpy(nouvelle.valeur, "--");
    nouvelle.unite = muet ? "micro muet" : "dB";
  } else {
    snprintf(nouvelle.valeur, sizeof(nouvelle.valeur), "%d", (int)lrintf(niveau));
    nouvelle.unite = "dB";
  }
  ecrireEtat(nouvelle.etat, sizeof(nouvelle.etat));
  ecrireFichier(nouvelle.fichier, sizeof(nouvelle.fichier));
  bool pareille = strcmp(nouvelle.titre, page.titre) == 0 &&
                  strcmp(nouvelle.valeur, page.valeur) == 0 && nouvelle.unite == page.unite &&
                  strcmp(nouvelle.etat, page.etat) == 0 &&
                  strcmp(nouvelle.fichier, page.fichier) == 0;
  if (pareille && millis() - dessin < RAFRAICHIR_MS) {
    return;
  }
  page = nouvelle;
  dessin = millis();
  ecran.clear();
  ecran.title(page.titre);
  ecran.value(page.valeur, page.unite);
  ecran.subtitle(page.etat, page.fichier);
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  micro.setWindow(FENETRE_MS);
  muet = !micro.begin();
  suivi.begin("BRUIT", "temps_s;reprise;lieu;niveau_db;max_db", PERIODE_S);
  if (suivi.last() != nullptr) {
    lieu = atoi(suivi.last());
  }
  entendu = millis();
}

void loop() {
  bool aEcrire = suivi.update();
  if (suivi.full()) {
    delay(PAUSE_MS);
    return;  // ne rien dessiner : l'écran garde « Fichier plein »
  }
  ecouter();
  bool depart = suivi.running() && !enMarche;
  enMarche = suivi.running();
  if (boutons.wasPressed(SteamiButton::B)) {
    lieu++;
    depart = enMarche;
  }
  if (depart) {
    parti = true;
    ecrireDepart();
  } else if (aEcrire) {
    ecrireNiveau();
  }
  if (!suivi.full()) {
    afficher();
  }
  delay(PAUSE_MS);
}
