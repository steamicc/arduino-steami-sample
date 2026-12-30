// ExAO : compter, minute par minute, les mouvements du poignet pendant une nuit.
//
// D'après la fiche Étudier la lumière et le sommeil du projet SteamCity (Wiki@LAB),
// CC BY-SA 4.0.
//
// « À quels moments de la nuit bouge-t-on ? » Ce programme est facultatif : il tourne
// sur une seconde carte, portée au poignet, pendant que la première suit la chambre avec
// le programme chambre-nuit. L'accéléromètre mesure les mouvements du bras ; toutes les
// minutes, le programme écrit leur nombre et le plus fort.
//
// Installation : la carte et sa batterie sont dans un boîtier rigide et fermé, tenu au
// poignet par un bracelet qui s'ouvre si l'on tire dessus. Serrer juste assez pour que
// le boîtier ne glisse pas : une carte qui ballotte compte ses propres secousses. AUCUN
// CÂBLE LA NUIT : charger la batterie dans la journée, bracelet retiré, puis débrancher.
// Ne jamais porter au lit une carte nue, une batterie qui dépasse, ni une batterie
// gonflée, abîmée, mouillée ou chaude. Retirer le bracelet s'il chauffe, s'il gêne ou
// s'il marque la peau, et le poser hors du lit. Demander l'autorisation des parents
// avant de mesurer une nuit.
//
// PAS ENCORE ESSAYÉ AU POIGNET : ni la chaleur du boîtier fermé, ni la durée de la
// batterie, ni le seuil ; ce croquis n'a pas encore été essayé sur une carte. Essayer
// d'abord éveillé, avec le bras posé sur la table : le programme est le même.
//
// Le bouton A démarre le relevé, puis le met en pause et le reprend. Noter sur papier
// l'heure du départ, puis, au matin, ce dont on se souvient (heure du coucher, réveils)
// pour le comparer à la courbe.
//
// La page devient noire 30 secondes après le départ, pour ne pas gêner le sommeil.
// L'écran de la V1c garde une faible lueur, et une LED bleue s'allume à chaque écriture :
// les couvrir d'une manche fine ou d'un cache. LA NUIT, APPUYER SUR B : la page se
// rallume 30 secondes, et le relevé continue. Sur une page noire, A la rallume aussi,
// sans mettre en pause : pour la pause, appuyer encore sur A. Un appui secoue la carte et
// peut compter pour un mouvement. Un défaut pendant la nuit ne rallume pas la page : au
// matin, appuyer sur B pour lire les messages.
//
// Pendant le relevé, l'écran donne le total des mouvements, minute en cours comprise,
// puis la durée. Ce total repart de 0 quand la carte redémarre ; le fichier, lui, garde
// toutes ses lignes.
//
// Ce qui est mesuré : immobile, la carte mesure environ 1 g, l'effet de la pesanteur,
// dans toutes les positions. Quand le bras bouge, la valeur s'en écarte, en plus ou en
// moins. Mais aucun capteur n'est parfait : une carte immobile peut lire un peu plus ou
// un peu moins que 1, selon la carte et selon sa position. Si cette erreur dépassait le
// seuil, elle ferait croire à un mouvement sans fin. Le programme retire donc la valeur
// au repos de cette carte, qu'il calcule en continu : une moyenne sur LECTURES_REPOS
// lectures environ. Quand le poignet change de position, la valeur au repos se corrige
// seule : par calcul, il reste environ un tiers de l'erreur après 30 secondes, presque
// rien après deux minutes.
//
// Un mouvement est un écart plus grand que SEUIL_G. Les secousses séparées de moins de
// 2 secondes comptent pour un seul mouvement : se retourner en compte un, et non dix.
// Chaque minute compte à part : un mouvement à cheval sur deux minutes est compté dans
// les deux, et une agitation sans arrêt donne 1 à chaque minute. Un petit nombre ne veut
// donc pas toujours dire une minute calme : lire aussi max_g.
//
// Régler le seuil : SEUIL_G = 0.05 est UNE VALEUR PROVISOIRE, qui dépend du bracelet et
// de la façon de le serrer. Avant le départ, l'écran montre en direct le plus grand écart
// de la dernière seconde, et « Mouvement » quand il dépasse le seuil :
// 1. mettre le bracelet, s'allonger ou poser le bras sur une table, et attendre deux
//    minutes ;
// 2. ne pas bouger : quelqu'un d'autre lit l'écran et note le plus grand écart ;
// 3. tourner le poignet, attendre deux minutes sans bouger, noter encore ; essayer trois
//    ou quatre positions ;
// 4. se retourner plusieurs fois, et noter les écarts ;
// 5. choisir un seuil entre les deux, au moins deux fois plus grand que l'écart au repos ;
// 6. le changer en tête du programme, et garder le même seuil pour toutes les nuits à
//    comparer.
//
// Fichier du disque USB, AGITE.CSV : temps_s;reprise;mouvements;max_g, une ligne par
// minute. temps_s compte les secondes depuis le départ, pauses comprises ; max_g est le
// plus grand écart de la minute, en g, même sous le seuil. Chaque départ (A, ou reprise
// après une coupure) écrit aussitôt une ligne aux deux cases vides, puis commence une
// minute entière ; la minute interrompue par une pause n'est pas enregistrée. Écarter les
// premières minutes : ce sont celles du coucher.
//
// « Capteur muet » : l'accéléromètre ne répond pas. Quand il manque plus de la moitié des
// mesures d'une minute, les deux cases restent VIDES : une case vide ne veut pas dire
// « aucun mouvement ». Si le message est là dès le démarrage, débrancher la carte (câble
// et batterie), puis la rebrancher.
//
// L'écran signale aussi : « 2 en attente » (lignes refusées par le disque, que le
// programme essaie de nouveau d'écrire), « 1 perdue » (ligne qui ne sera jamais écrite),
// « Non enregistré » (pas de disque, ou choix « sans fichier » : les mesures vont
// seulement sur la console).
//
// Limites : l'accéléromètre est lu quelques dizaines de fois par seconde ; un choc très
// bref peut passer entre deux lectures. Rien n'est mesuré pendant l'écriture d'une ligne
// (jusqu'à 1 seconde par minute, un peu plus quand le disque refuse) : un mouvement court
// peut y être perdu. La carte mesure la longueur totale de l'accélération, où la pesanteur
// domine : tourner lentement le poignet se voit mal, et une secousse à l'horizontale aussi
// (il faut environ 0,3 g pour un écart de 0,05 g, alors que 0,05 g suffit de haut en bas).
// Seul ce bras est suivi : les jambes et l'autre bras peuvent bouger sans être comptés. Un
// poignet immobile ne prouve pas que l'on dort : ce relevé n'est pas un examen du sommeil.
//
// Après une coupure (batterie vide, puis rechargée), le relevé continue seul au bout de
// 30 secondes, et reprise augmente de 1. La page s'éclaire alors une à deux minutes. Un
// appui sur A pendant ces 30 secondes annule la reprise : rien n'est enregistré tant que
// l'on n'appuie pas encore sur A. La durée de la coupure n'est pas comptée : noter l'heure
// de la reprise. En rechargeant une batterie vidée pendant la nuit, appuyer sur A pendant
// ce décompte : sinon, le relevé continue sur la table.
//
// Le fichier est limité à 16 000 octets, soit environ 15 heures : une seule nuit par
// fichier. Quand il est plein, le relevé s'arrête, et la page rallumée affiche « Fichier
// plein ». Pour l'effacer après l'avoir copié, tenir B pendant le démarrage, jusqu'au
// message « Effacement ». La puce de la carte ne garde qu'un seul fichier, partagé avec
// les autres programmes : si un autre fichier est là, l'écran le dit (B l'efface, A
// continue sans fichier).
//
// Pour lire le fichier : B (rallumer la page), A (pause), attendre qu'il n'y ait plus de
// ligne en attente, puis retirer le bracelet. Débrancher la batterie, et le câble USB s'il
// est branché : sans cela, l'ordinateur ne voit pas les nouvelles lignes, et le bouton
// Reset ne suffit pas. Brancher ensuite le câble USB à l'ordinateur : le fichier est sur le
// lecteur STEAMI. La carte redémarre : appuyer sur A pendant le décompte pour que rien ne
// s'ajoute.
//
// Matériel : la carte seule (accéléromètre, écran, boutons A et B, disque USB), sur toutes
// les révisions, sa batterie, un boîtier fermé et un bracelet.
//
// Fichiers à garder ensemble : releve.h, releve.cpp, suivi.h et suivi.cpp doivent rester
// dans le dossier du croquis, à côté d'agitation-nuit.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/agitation-nuit de micropython-steami-sample. Le
// fichier d'un langage se continue dans l'autre.

#include <SteamiAccelerometer.h>
#include <SteamiButtons.h>
#include <SteamiScreen.h>

#include "suivi.h"

const float SEUIL_G = 0.05;      // provisoire : à régler au poignet, voir « Régler le seuil »
const uint32_t PERIODE_S = 60;   // une ligne par minute
const uint32_t CALME_MS = 2000;  // deux secousses plus proches que cela : un seul mouvement
// La valeur au repos est la moyenne de ces dernières lectures, environ.
const uint32_t LECTURES_REPOS = 1000;
const uint32_t ECLAIRAGE_MS = 30000;  // la page devient noire après ce temps
const uint32_t FENETRE_MS = 1000;     // l'écran montre le plus grand écart de chaque seconde
const uint32_t PAUSE_MS = 20;

SteamiScreen ecran;
SteamiButtons boutons;
SteamiAccelerometer accelerometre;
LongRecorder suivi(ecran, boutons);

float repos = NAN;      // la valeur au repos, en g
uint32_t lectures = 0;  // réponses du capteur prises dans repos

unsigned long mouvements = 0;  // de la période
unsigned long total = 0;       // des lignes écrites depuis le démarrage
float maxG = 0;
uint32_t essais = 0;  // lectures demandées dans la période
uint32_t reponses = 0;
bool secoue = false;    // une secousse a eu lieu dans la période...
uint32_t secousse = 0;  // ... la dernière à cette heure

float pic = NAN;      // plus grand écart de la seconde en cours
bool mesure = false;  // une première seconde est finie
float ecart = NAN;    // écart de la dernière seconde finie : NAN si le capteur est muet
uint32_t fenetre = 0;

bool noir = false;    // page noire : ni dessin, ni message de suivi
uint32_t depuis = 0;  // heure du dernier allumage de la page
bool parti = false;   // le relevé a déjà démarré
bool enMarche = false;
bool plein = false;

struct Page {
  char titre[24];
  char valeur[16];
  char mesure[32];
  char etat[24];
};
Page page;
bool redessiner = true;

void allumer() {
  noir = false;
  suivi.setDark(false);
  depuis = millis();
}

// Page noire, si elle est allumée depuis assez longtemps.
void eteindre() {
  if (!noir && millis() - depuis >= ECLAIRAGE_MS) {
    ecran.clear();
    ecran.show();
    noir = true;
    suivi.setDark(true);
  }
}

// Lit le capteur une fois et met à jour les mouvements, le maximum et la valeur au repos.
void mesurer() {
  essais++;
  float norme = accelerometre.strength();
  uint32_t maintenant = millis();
  if (!isnan(norme)) {  // le capteur a répondu
    reponses++;
    if (lectures == 0) {
      repos = norme;
    }
    float distance = fabsf(norme - repos);
    // Moyenne simple au début, puis moyenne glissante.
    if (lectures < LECTURES_REPOS) {
      lectures++;
    }
    repos += (norme - repos) / lectures;
    if (distance > maxG) {
      maxG = distance;
    }
    if (!(pic >= distance)) {  // vrai aussi quand pic est encore NAN
      pic = distance;
    }
    if (distance > SEUIL_G) {
      if (!secoue || maintenant - secousse >= CALME_MS) {
        mouvements++;
      }
      secoue = true;
      secousse = maintenant;
    }
  }
  if (maintenant - fenetre >= FENETRE_MS) {
    ecart = pic;
    mesure = true;
    pic = NAN;
    fenetre = maintenant;
  }
}

void nouvellePeriode() {
  mouvements = 0;
  maxG = 0;
  essais = 0;
  reponses = 0;
  secoue = false;  // une agitation qui continue compte aussi dans la nouvelle période
}

// Une ligne aux cases vides, puis une période entière, sans les mouvements d'avant.
void ecrireDepart() {
  suivi.restartPeriod();
  suivi.record("nan;nan");
  nouvellePeriode();
}

void ecrireMouvements() {
  if (2 * reponses < essais || reponses == 0) {  // capteur muet : cases vides, et non 0
    suivi.record("nan;nan");
  } else {
    char maximum[16];
    char ligne[40];
    formatNumber(maxG, 3, maximum);
    snprintf(ligne, sizeof(ligne), "%lu;%s", mouvements, maximum);
    suivi.record(ligne);
    total += mouvements;
  }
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
  } else if (isnan(ecart)) {
    snprintf(texte, taille, "Agitation");  // capteur muet : ni « Repos », ni « Mouvement »
  } else {
    snprintf(texte, taille, ecart > SEUIL_G ? "Mouvement" : "Repos");
  }
}

// « Seuil 0.05 g » : trois décimales au plus, sans zéros inutiles.
void ecrireSeuil(char* texte, size_t taille) {
  char seuil[16];
  formatNumber(SEUIL_G, 3, seuil);
  size_t fin = strlen(seuil);
  while (seuil[fin - 1] == '0' && seuil[fin - 2] != '.') {
    seuil[--fin] = '\0';
  }
  snprintf(texte, taille, "Seuil %s g", seuil);
}

void ecrireDuree(char* texte, size_t taille) {
  unsigned long minutes = suivi.timeS() / 60;
  if (minutes >= 60) {
    snprintf(texte, taille, "%lu h %02lu min", minutes / 60, minutes % 60);
  } else {
    snprintf(texte, taille, "%lu min", minutes);
  }
}

// Les deux lignes du bas (14 caractères au plus, 13 sur la dernière).
void ecrireDetails(Page& nouvelle) {
  char* texte = nouvelle.mesure;
  const size_t taille = sizeof(nouvelle.mesure);
  if (suivi.resumeIn() > 0) {
    snprintf(texte, taille, "A : attendre");
    snprintf(nouvelle.etat, sizeof(nouvelle.etat),
             petitEcran() ? "Reprise %lu s" : "Reprise : %lu s", (unsigned long)suivi.resumeIn());
  } else if (suivi.running()) {
    // Le total, et non la minute en cours : au matin, « 0 mouvement » ferait croire à une
    // nuit immobile.
    unsigned long nombre = total + mouvements;
    if (nombre > 999) {  // 14 caractères au plus
      snprintf(texte, taille, "Total : %lu", nombre);
    } else {
      snprintf(texte, taille, "%lu mouvement%s", nombre, nombre > 1 ? "s" : "");
    }
    ecrireDuree(nouvelle.etat, sizeof(nouvelle.etat));
  } else {
    ecrireSeuil(texte, taille);
    snprintf(nouvelle.etat, sizeof(nouvelle.etat),
             parti || suivi.timeS() > 0 ? "A : reprendre" : "A : démarrer");
  }
  if (isnan(ecart)) {
    snprintf(texte, taille, "Capteur muet");
  }
}

// Redessine la page, seulement si quelque chose a changé.
void afficher() {
  if (noir || !mesure) {
    return;
  }
  Page nouvelle = {};
  ecrireTitre(nouvelle.titre, sizeof(nouvelle.titre));
  ecrireDetails(nouvelle);
  if (isnan(ecart)) {
    strcpy(nouvelle.valeur, "--");
  } else {
    formatNumber(ecart, 3, nouvelle.valeur);
  }
  bool pareille = strcmp(nouvelle.titre, page.titre) == 0 &&
                  strcmp(nouvelle.valeur, page.valeur) == 0 &&
                  strcmp(nouvelle.mesure, page.mesure) == 0 &&
                  strcmp(nouvelle.etat, page.etat) == 0;
  if (pareille && !redessiner) {
    return;
  }
  redessiner = false;
  page = nouvelle;
  ecran.clear();
  ecran.title(page.titre);
  ecran.value(page.valeur, isnan(ecart) ? nullptr : "g");
  ecran.subtitle(page.mesure, page.etat);
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  accelerometre.begin();
  suivi.begin("AGITE", "temps_s;reprise;mouvements;max_g", PERIODE_S);
  fenetre = millis();
}

void loop() {
  // Page noire ou fichier plein : A rallume seulement. Il n'est lu qu'une fois par tour,
  // ici : une seconde lecture dans suivi.update() prendrait parfois l'appui pour une pause.
  bool pause = boutons.wasPressed(SteamiButton::A);
  bool appui = boutons.wasPressed(SteamiButton::B);
  if (noir || suivi.full()) {
    appui = pause || appui;
    pause = false;
  }
  if (appui) {
    allumer();
    redessiner = true;
  }
  bool aEcrire = suivi.update(pause);
  mesurer();
  bool depart = suivi.running() && !enMarche;
  enMarche = suivi.running();
  if (depart) {
    parti = true;
    allumer();
    ecrireDepart();
    redessiner = true;
  } else if (aEcrire) {
    ecrireMouvements();
    redessiner = true;  // record() a pu afficher un message
  }
  if (suivi.full() && !plein) {
    plein = true;
    if (!noir) {
      allumer();  // laisse le temps de lire « Fichier plein »
    }
  }
  if (parti && (enMarche || suivi.full())) {
    eteindre();
  }
  if (!suivi.full()) {  // sinon, l'écran garde « Fichier plein »
    afficher();
  }
  delay(PAUSE_MS);
}
