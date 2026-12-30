// ExAO : comparer un panneau qui suit la lumière et un panneau fixe.
//
// D'après la fiche Construire un panneau solaire auto-orientable du projet The Dexter Lab
// (Wiki@LAB), CC BY-SA 4.0.
//
// Un servo tourne un bras qui porte le panneau et deux modules Light Sensor, un de chaque
// côté d'une cloison. Mode « suit » : tant qu'un côté reçoit plus de lumière que l'autre,
// le bras tourne vers lui, de 1 degré toutes les 0,2 seconde au plus. Mode « fixe » : le
// bras reste au milieu. La moyenne des deux lumières, en grand sur l'écran, sert à comparer
// les deux modes.
//
// A démarre une série, A l'arrête. Le bras va d'abord lentement au milieu, puis les mesures
// commencent. À l'arrêt seulement :
// - la croix (gauche ou droite) change de mode ;
// - B échange les deux capteurs, si le bras fuit la lumière (à refaire après un
//   redémarrage).
//
// L'écran montre l'angle du bras, puis la lumière à gauche (G) et à droite (D). Pour
// comparer : une série par mode, avec la même lampe, aux mêmes places et pendant la même
// durée.
//
// Une ligne toutes les 2 secondes, dans le fichier PANNEAU.CSV du disque USB de la carte et
// sur la console série (115200 bauds) : serie;mode;temps_s;angle;gauche_pct;droite_pct. La
// puce de la carte ne garde qu'un seul fichier, partagé avec les autres programmes : si un
// autre fichier est là, l'écran le dit (B l'efface, A continue sans fichier). Après un
// redémarrage, les lignes s'ajoutent à la suite, après une ligne vide, et les séries
// repartent de 1. Pour un fichier vide, tenir B pendant le démarrage jusqu'au message
// « Effacement ». Pour voir le fichier sur le lecteur STEAMI, débrancher le câble USB, et
// aussi la batterie si elle est branchée, puis rebrancher (le bouton Reset ne suffit pas).
// Le fichier est limité à 16 000 octets, soit au moins 18 minutes de mesures en tout ;
// ensuite, « fichier plein » : les mesures continuent sur la console. « sans fichier » : pas
// de disque au démarrage (redémarrer la carte), choix « sans fichier », ou écriture refusée
// (nouvel essai à la série suivante).
//
// Module absent, « Surcharge » ou « Power inactif » (vérifier le chargeur) : l'écran le
// dit, le bras s'arrête et rien n'est écrit ; la série reprend seule, et le temps a
// continué. L'absence du module Power est vue après 2 secondes. Chaque capteur garde son
// côté quand il est rebranché.
//
// Premier mouvement : si le module Servo ne tient pas encore le bras, celui-ci va d'un coup
// au milieu. Le placer à la main vers le milieu avant de brancher le chargeur, et écarter
// les doigts. À l'arrêt, le module tient le bras où il est ; débrancher le chargeur pour le
// libérer.
//
// La mesure est un pourcentage de la plus grande valeur du module, ni un éclairement en
// lux, ni une énergie. Deux capteurs diffèrent un peu sous la même lumière : la zone morte
// (ZONE_MORTE) évite que le bras bouge pour si peu. L'augmenter si le bras hésite, la
// diminuer s'il ne suit pas une lumière faible. Si les deux côtés restent à leur maximum,
// éloigner la lampe.
//
// Matériel : deux modules Light Sensor (kit Jacdac A de KittenBot), les modules Servo et
// Power (kit B), le chargeur du module Power et un servo sur la sortie 1. Sans module
// Power, le bras ne bouge pas : le connecteur de la carte ne donne pas assez de courant
// pour un servo.
//
// Fichiers à garder ensemble : releve.h et releve.cpp doivent rester dans le dossier du
// croquis, à côté de panneau-oriente.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/panneau-oriente de micropython-steami-sample. Le
// fichier d'un langage se continue dans l'autre.

#include <SteamiButtons.h>
#include <SteamiJacdac.h>
#include <SteamiScreen.h>

#include <utility>

#include "releve.h"

const float ZONE_MORTE = 3;  // écart de lumière (en points de %) qui ne fait pas bouger le bras
const int ANGLE_MIN = 30;    // limites du bras, en degrés
const int ANGLE_MAX = 150;
const int MILIEU = 90;
const int PAS_DEG = 1;  // au plus un pas par cycle
const uint32_t CYCLE_MS = 200;
const uint32_t PERIODE_S = 2;  // une ligne du fichier toutes les 2 secondes
const int SORTIE = 1;          // sortie du module Servo
const int REPOS = 5;           // cycles d'attente au milieu avant la première mesure

const uint32_t AFFICHAGE_MS = 1000;
const uint32_t RAPPEL_MS = 1000;   // renvoyer un angle inchangé : le module a pu redémarrer
const int32_t SURCHARGE_MS = 5000;  // durée du message
const uint32_t PAUSE_MS = 20;
const int INCONNU = -1;  // angle du bras avant le premier ordre

// Le service « servo » de Jacdac et ses deux registres.
const uint32_t CLASSE_SERVO = 0x12FC9103;
const uint16_t REGISTRE_MARCHE = 0x01;
const uint16_t REGISTRE_ANGLE = 0x02;  // en 1/65536 de degré

const int GAUCHE = 0;
const int DROITE = 1;

enum Etat { ARRET, PLACEMENT, SERIE };  // PLACEMENT : le bras va au milieu
const char* const MODES[] = {"suit", "fixe"};
const int FIXE = 1;

SteamiScreen ecran;
SteamiButtons boutons;
Recorder releve(ecran, boutons);
JacdacLightSensor capteurs[2] = {JacdacLightSensor(0), JacdacLightSensor(1)};
JacdacServo servo(0, SORTIE);
JacdacPowerModule alimentation;

String cotes[2];              // identifiants des modules à gauche et à droite
float lumieres[2];            // en pourcentage ; NAN sans réponse
char pageMontree[120] = "";  // les textes déjà à l'écran

Etat etat = ARRET;
int mode = 0;
int serie = 0;
int angle = INCONNU;          // dernier angle reçu par le servo
uint32_t envoi = 0;           // heure du dernier ordre reçu
bool ordrePerdu = false;      // le dernier ordre est resté sans réponse
uint32_t sortieAllumee = 0;   // le démarrage du module pendant lequel sa sortie a été allumée
const char* defaut = nullptr;  // ce qui empêche de mesurer
String courant;                // état du module Power
uint32_t controle = 0;         // heure de sa dernière lecture
int32_t surcharge = 0;         // durée restante du message
int repos = 0;
uint64_t tempsMs = 0;   // depuis le début de la série
uint64_t echeance = 0;  // de la prochaine ligne
uint32_t avant = 0;     // le tour précédent
uint32_t cycle = 0;
uint32_t dessin = 0;

// Le multiple suivant de la période : un retard ne décale pas les autres lignes.
uint64_t prochaineEcheance(uint64_t temps) {
  const uint32_t periodeMs = PERIODE_S * 1000;
  return (temps / periodeMs + 1) * periodeMs;
}

// L'angle suivant : un pas vers le côté le plus éclairé, dans les limites.
int versLaLumiere(int depuis, float gauche, float droite) {
  const float ecart = droite - gauche;
  if (fabsf(ecart) <= ZONE_MORTE) {
    return depuis;
  }
  return constrain(depuis + (ecart > 0 ? PAS_DEG : -PAS_DEG), ANGLE_MIN, ANGLE_MAX);
}

// L'angle suivant sur le chemin du but, un pas à la fois.
int approcher(int depuis, int but) {
  return depuis + constrain(but - depuis, -PAS_DEG, PAS_DEG);
}

// Met à jour les deux côtés ; presents : les deux modules qui répondent, dans l'ordre de
// leurs identifiants. Un module inconnu prend la place de celui qui manque.
void attribuer(String* places, const String* presents) {
  int suivant = 0;
  for (int cote = GAUCHE; cote <= DROITE; cote++) {
    if (places[cote] == presents[0] || places[cote] == presents[1]) {
      continue;
    }
    const String& autre = places[1 - cote];
    if (presents[suivant] == autre) {
      suivant++;  // il a déjà sa place
    }
    places[cote] = presents[suivant];
  }
}

// Lit les lumières à gauche et à droite.
//
// Les côtés suivent l'identifiant des modules : après un débranchement, la bibliothèque peut
// donner à un objet JacdacLightSensor le module de l'autre. Un module débranché garde son
// côté ; il n'est remplacé que si deux capteurs répondent.
void lire() {
  String modules[2];
  float lues[2] = {NAN, NAN};
  for (int i = 0; i < 2; i++) {
    modules[i] = capteurs[i].deviceId();
    if (modules[i].length() > 0) {
      lues[i] = capteurs[i].lightLevel();
    }
  }
  if (modules[0].length() > 0 && modules[1].length() > 0) {
    if (modules[1] < modules[0]) {
      std::swap(modules[0], modules[1]);
      std::swap(lues[0], lues[1]);
    }
    attribuer(cotes, modules);
  }
  for (int cote = GAUCHE; cote <= DROITE; cote++) {
    lumieres[cote] = NAN;
    for (int i = 0; i < 2; i++) {
      if (modules[i].length() > 0 && modules[i] == cotes[cote]) {
        lumieres[cote] = lues[i];
      }
    }
  }
}

// Le module Servo sur le bus Jacdac, ou nullptr.
const JacdacDevice* moduleServo() {
  const String identifiant = servo.deviceId();
  for (size_t i = 0; i < Jacdac.deviceCount(); i++) {
    char trouve[2 * JACDAC_ID_SIZE + 1];
    jacdacHexId(Jacdac.device(i).id, trouve);
    if (identifiant == trouve) {
      return &Jacdac.device(i);
    }
  }
  return nullptr;
}

// Le numéro du service de la sortie du servo ; 0 si le module ou la sortie manque.
uint8_t serviceServo(const JacdacDevice* module) {
  int sorties = 0;
  for (uint8_t i = 0; module != nullptr && i < module->serviceCount; i++) {
    if (module->services[i] == CLASSE_SERVO && ++sorties == SORTIE) {
      return i + 1;
    }
  }
  return 0;
}

// L'angle que le module tient déjà (la carte a redémarré, pas lui), ou INCONNU.
int angleTenu() {
  JacdacBus::Guard garde(Jacdac);  // la liste des modules ne change pas pendant la recherche
  const JacdacDevice* module = moduleServo();
  const uint8_t service = serviceServo(module);
  uint8_t marche = 0;
  uint8_t taille = sizeof(marche);
  if (service == 0 || !Jacdac.get(*module, service, REGISTRE_MARCHE, &marche, taille) ||
      taille == 0 || marche == 0) {
    return INCONNU;
  }
  int32_t position = 0;
  taille = sizeof(position);
  if (!Jacdac.get(*module, service, REGISTRE_ANGLE, reinterpret_cast<uint8_t*>(&position),
                  taille) ||
      taille != sizeof(position) || position < 0) {
    return INCONNU;
  }
  return lround(position / 65536.0);
}

// Envoie l'angle s'il change, avant une ligne et de temps en temps ; faux sans réponse.
//
// servo.setAngle() ne dit pas si le module a reçu l'ordre : ici, l'angle n'est retenu que si
// le module a répondu.
bool commander(int nouveau, bool ligne = false) {
  if (nouveau == angle && !ligne && millis() - envoi < RAPPEL_MS) {
    return true;
  }
  JacdacBus::Guard garde(Jacdac);
  const JacdacDevice* module = moduleServo();
  const uint8_t service = serviceServo(module);
  if (service == 0) {
    return false;
  }
  const uint32_t demarrage = module->generation;
  const int32_t position = nouveau * 65536L;
  const uint8_t marche = 1;
  ordrePerdu = !Jacdac.set(*module, service, REGISTRE_ANGLE,
                           reinterpret_cast<const uint8_t*>(&position), sizeof(position));
  if (!ordrePerdu && sortieAllumee != demarrage) {
    // Après l'angle, pour que le bras y aille directement. Un module qui démarre a ses
    // sorties éteintes.
    ordrePerdu = !Jacdac.set(*module, service, REGISTRE_MARCHE, &marche, sizeof(marche));
  }
  if (ordrePerdu) {
    sortieAllumee = 0;  // le module a pu redémarrer sans que la bibliothèque le voie
    return false;       // angle reste celui que le bras a reçu
  }
  sortieAllumee = demarrage;
  angle = nouveau;
  envoi = millis();
  return true;
}

// Le module Servo est là, et il a répondu au dernier ordre ou s'est annoncé depuis.
bool servoPresent() {
  JacdacBus::Guard garde(Jacdac);
  const JacdacDevice* module = moduleServo();
  return serviceServo(module) != 0 && !(ordrePerdu && module->mute);
}

// Ce qui empêche de mesurer (texte de l'écran), ou nullptr.
const char* chercherDefaut() {
  const uint32_t maintenant = millis();
  if (maintenant - controle >= AFFICHAGE_MS) {
    controle = maintenant;
    courant = alimentation.status();
    const bool coupure = alimentation.wasOverloaded();
    if (coupure || courant == "OVERLOAD") {
      surcharge = SURCHARGE_MS;
    } else if (surcharge > 0) {
      surcharge -= AFFICHAGE_MS;
    }
  }
  if (surcharge > 0) {
    return "Surcharge";
  }
  if (!alimentation.isConnected()) {
    return "Power absent";
  }
  if (courant == "DISALLOWED") {
    return "Power inactif";
  }
  if (!servoPresent()) {
    return "Servo absent";
  }
  if (isnan(lumieres[GAUCHE]) || isnan(lumieres[DROITE])) {
    return "Capteur absent";
  }
  return nullptr;
}

// Redessine l'écran, seulement si quelque chose a changé (14 caractères au plus par ligne, 13 sur
// la dernière).
void afficher() {
  const float moyenne = (lumieres[GAUCHE] + lumieres[DROITE]) / 2;
  char titre[24];
  snprintf(titre, sizeof(titre), "Panneau %s", MODES[mode]);
  char valeur[16] = "--";
  if (!isnan(moyenne)) {
    formatNumber(moyenne, 1, valeur);
  }
  char detail[40];
  if (defaut != nullptr) {
    strcpy(detail, defaut);
  } else if (etat == PLACEMENT) {
    strcpy(detail, "vers le milieu");
  } else {
    char gauche[16];
    char droite[16];
    formatNumber(lumieres[GAUCHE], 0, gauche);
    formatNumber(lumieres[DROITE], 0, droite);
    if (etat == SERIE) {
      snprintf(detail, sizeof(detail), "%d° G%s D%s", angle, gauche, droite);
    } else {
      snprintf(detail, sizeof(detail), "G%s D%s", gauche, droite);
    }
  }
  const char* action = etat == ARRET ? "A : démarrer" : "A : arrêter";
  const char* fichier = nullptr;
  if (!releve.ready()) {
    fichier = releve.full() ? "fichier plein" : "sans fichier";
  }

  char page[sizeof(pageMontree)];
  snprintf(page, sizeof(page), "%s|%s|%s|%s|%s", titre, valeur, detail,
           fichier != nullptr ? fichier : "", action);
  if (strcmp(page, pageMontree) == 0) {
    return;
  }
  strcpy(pageMontree, page);
  ecran.clear();
  ecran.title(titre);
  ecran.value(valeur, isnan(moyenne) ? nullptr : "%");
  if (fichier != nullptr) {
    ecran.subtitle(detail, fichier, action);
  } else {
    ecran.subtitle(detail, action);
  }
  ecran.show();
}

// Un pas vers le milieu, puis un temps de repos avant la première mesure.
void placerAuMilieu() {
  if (angle == MILIEU) {
    repos--;
    commander(MILIEU);
  } else {
    const int depart = angle == INCONNU ? angleTenu() : angle;
    commander(depart == INCONNU ? MILIEU : approcher(depart, MILIEU));
  }
  if (repos < 0) {
    etat = SERIE;
    serie++;
    tempsMs = 0;
    echeance = 0;
    releve.retry();  // écriture refusée : un essai par série
  }
}

// Tourne le bras si le mode le demande, et écrit une ligne si c'est l'heure.
void mesurer() {
  // Le bras part avant l'écriture, de durée variable : ses pas restent réguliers. La ligne
  // garde l'angle où la lumière a été lue.
  char gauche[16];
  char droite[16];
  char ligne[80];
  snprintf(ligne, sizeof(ligne), "%d;%s;%lu;%d;%s;%s", serie, MODES[mode],
           static_cast<unsigned long>(tempsMs / 1000), angle,
           formatNumber(lumieres[GAUCHE], 1, gauche), formatNumber(lumieres[DROITE], 1, droite));
  const bool prevue = tempsMs >= echeance;
  const int but = mode == FIXE ? MILIEU : versLaLumiere(angle, lumieres[GAUCHE], lumieres[DROITE]);
  if (commander(but, prevue) && prevue) {
    echeance = prochaineEcheance(tempsMs);
    releve.record(ligne);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  releve.begin("PANNEAU", "serie;mode;temps_s;angle;gauche_pct;droite_pct");
  lire();  // la recherche des modules (0,6 s) se fait ici
  envoi = millis();
  controle = envoi - AFFICHAGE_MS;  // lire le module Power dès maintenant
  defaut = chercherDefaut();
  // Un appui pendant le démarrage ne compte pas.
  boutons.wasPressed(SteamiButton::A);
  boutons.wasPressed(SteamiButton::B);
  boutons.wasPressed(SteamiButton::LEFT);
  boutons.wasPressed(SteamiButton::RIGHT);
  afficher();
  avant = cycle = dessin = millis();
}

void loop() {
  const uint32_t maintenant = millis();
  // De petits écarts : le temps reste juste même quand millis() repart de 0.
  tempsMs += maintenant - avant;
  avant = maintenant;

  // Tout lire à chaque tour : un appui ignoré ne ressort pas plus tard.
  const bool appuiA = boutons.wasPressed(SteamiButton::A);
  const bool appuiB = boutons.wasPressed(SteamiButton::B);
  const bool appuiGauche = boutons.wasPressed(SteamiButton::LEFT);
  const bool appuiDroite = boutons.wasPressed(SteamiButton::RIGHT);
  bool change = true;
  if (appuiA) {
    etat = etat == ARRET ? PLACEMENT : ARRET;
    repos = REPOS;
  } else if (etat == ARRET && appuiB) {
    std::swap(cotes[GAUCHE], cotes[DROITE]);
  } else if (etat == ARRET && (appuiGauche || appuiDroite)) {
    mode = 1 - mode;
  } else {
    change = false;
  }

  if (change || maintenant - cycle >= CYCLE_MS) {
    cycle = maintenant;
    const Etat ancienEtat = etat;
    const char* const ancienDefaut = defaut;
    lire();
    defaut = chercherDefaut();
    if (etat == PLACEMENT && defaut == nullptr) {
      placerAuMilieu();
    }
    if (etat == SERIE && defaut == nullptr) {
      mesurer();
    }
    if (change || etat != ancienEtat || defaut != ancienDefaut ||
        maintenant - dessin >= AFFICHAGE_MS) {
      dessin = maintenant;
      afficher();
    }
  }
  delay(PAUSE_MS);
}
