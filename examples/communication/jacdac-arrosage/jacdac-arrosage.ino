// Arrosage automatique Jacdac : quand la terre est plus sèche que le seuil, une
// petite pompe arrose par petites doses : 3 secondes, puis une pause de 20
// secondes pour que l'eau descende, tant que l'humidité reste sous le seuil. La
// molette du Dial Button règle le seuil, de 2 % par cran (30 % au départ).
// L'anneau montre l'humidité, de 0 à 8 LED : bleu, ou orange sous le seuil.
//
// Si 5 doses n'ont pas fait monter l'humidité d'au moins 3 points, la réserve
// est sans doute vide : la pompe s'arrête, l'anneau devient rouge et l'écran
// demande « Réserve vide ? ». Remplir la réserve, puis appuyer sur la molette.
// Si un module est débranché, la pompe s'arrête et l'écran le dit. Si le module
// Relay redémarre, son contact s'ouvre : le croquis le referme au tour suivant.
//
// Matériel : les modules Moisture Sensor, Dial Button et LED Lights du Climate
// Action Kit de Forward Education, les modules Relay et Power du kit Jacdac B de
// KittenBot, branchés sur le connecteur Jacdac de la carte, l'écran, et une
// petite pompe de 5 V et 1 A au plus. Seule la sonde va dans la terre : garder
// les composants et la carte au sec.
//
// Alimentation : la pompe a sa propre pile ou alimentation, dont un fil passe
// par le contact du relais. Ce contact accepte 5 V et 1 A au plus : ne JAMAIS y
// brancher le secteur. Les modules demandent plus de courant que le connecteur
// de la carte n'en donne : brancher aussi le module Power du kit B, avec son
// chargeur (sans lui, une ligne J05 s'affiche).
//
// Ne pas laisser fonctionner sans surveillance : si la carte s'arrête pendant
// une dose, le contact peut rester fermé et la pompe continuer. Prendre une
// petite réserve, qui ne puisse rien inonder, et couper l'alimentation de la
// pompe avant d'arrêter la carte ou de la reprogrammer.
//
// Bibliothèque : STeaMi, avec SteamiJacdac.
//
// Pas encore essayé avec les vrais modules.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacMoistureSensor capteur;
JacdacRotaryButton molette;
JacdacRgbRing anneau;
JacdacRelay relais;

const int SEUIL_DEPART = 30;             // %
const int PAS = 2;                       // % par cran de la molette
const int CRANS_MAX = 10;                // en un tour de boucle : au-delà, elle a redémarré
const unsigned long DUREE_DOSE = 3000;   // ms de pompe
const unsigned long DUREE_PAUSE = 20000; // ms pour que l'eau descende
const int DOSES_MAX = 5;                 // doses sans progrès avant l'alerte
const float PROGRES = 3;                 // points gagnés qui prouvent que l'eau arrive
const int NB_LED = 8;
const int RAPPEL = 10;                   // tours : image renvoyée à l'anneau, s'il a redémarré

const int BLEU[3] = {0, 0, 255};
const int ORANGE[3] = {255, 100, 0};
const int ROUGE[3] = {255, 0, 0};

const int REPOS = 0;
const int DOSE = 1;
const int PAUSE = 2;
const int ALERTE = 3;
const char* const TEXTES[3] = {"Pompe arrêtée", "Pompe en marche", "Pause"};

// L'arrosage : sa phase, et le nombre de doses depuis que l'humidité valait depart.
struct Arrosage {
  int phase;
  int doses;
  float depart;
};

// Ce que montre l'anneau
struct Image {
  int nombre;  // LED allumées
  const int* couleur;
};

Arrosage arrosage = {REPOS, 0, 0};
unsigned long debut = 0;  // début de la phase
int seuil = SEUIL_DEPART;
float repere = NAN;       // dernière position de la molette
bool pompe = false;       // la pompe doit tourner
String affiche;           // ce que montre l'écran
int tours = 0;            // depuis le dernier envoi à l'anneau
Image dessin = {-1, BLEU};  // ce que montre l'anneau, -1 : rien d'envoyé

// La suite de l'arrosage. La pompe ne tourne que pendant DOSE. ecoule : ms depuis
// le début de la phase. humidite : NAN sans mesure sûre (module débranché).
Arrosage decider(Arrosage a, unsigned long ecoule, float humidite, int niveauSeuil, bool appui) {
  if (a.phase == ALERTE) {
    if (appui) {
      return {REPOS, 0, 0};
    }
    return a;
  }
  if (isnan(humidite)) {  // jamais d'arrosage, et le compte des doses est gardé
    if (a.phase == DOSE) {
      a.phase = PAUSE;
    }
    return a;
  }
  if (a.phase == DOSE) {
    if (ecoule >= DUREE_DOSE) {
      a.phase = PAUSE;
    }
    return a;
  }
  if (a.phase == PAUSE && ecoule < DUREE_PAUSE) {
    return a;
  }
  if (humidite >= niveauSeuil) {
    return {REPOS, 0, 0};
  }
  if (a.doses == 0 || humidite >= a.depart + PROGRES) {
    return {DOSE, 1, humidite};
  }
  if (a.doses >= DOSES_MAX) {
    return {ALERTE, a.doses, a.depart};
  }
  return {DOSE, a.doses + 1, a.depart};
}

// Le seuil après avoir tourné la molette, entre 0 et 100 %.
int regler(int niveauSeuil, int crans) {
  return constrain(niveauSeuil + PAS * crans, 0, 100);
}

// Le seuil réglé par la molette, de ancienne à position. Un grand saut n'est pas une main.
int suivre(int niveauSeuil, float ancienne, float position) {
  if (!(fabsf(position - ancienne) <= CRANS_MAX)) {  // ou NAN
    return niveauSeuil;
  }
  return regler(niveauSeuil, lrintf(position - ancienne));
}

Image image(int phase, float humidite) {
  if (phase == ALERTE) {
    return {NB_LED, ROUGE};
  }
  if (isnan(humidite)) {  // pas de mesure
    return {0, BLEU};
  }
  return {(int)lrintf(humidite * NB_LED / 100), humidite < seuil ? ORANGE : BLEU};
}

// Le nom du premier module qui manque, ou nullptr.
const char* moduleAbsent(float humidite, float position) {
  if (isnan(humidite)) {
    return "Humidité";
  }
  if (isnan(position)) {
    return "Dial Button";
  }
  if (!relais.isConnected()) {
    return "Relais";
  }
  if (!anneau.isConnected()) {
    return "Anneau";
  }
  return nullptr;
}

void allumer(Image nouveau) {
  for (int i = 0; i < NB_LED; i++) {
    if (i < nouveau.nombre) {
      anneau.setPixel(i, nouveau.couleur[0], nouveau.couleur[1], nouveau.couleur[2]);
    } else {
      anneau.setPixel(i, 0, 0, 0);
    }
  }
  anneau.show();
}

void afficher(const char* manquant, float humidite) {
  int niveau = isnan(humidite) ? -1 : (int)lrintf(humidite);
  String nouveau = String(manquant ? manquant : "") + ' ' + arrosage.phase + ' ' + niveau;
  nouveau += ' ';
  nouveau += seuil;
  if (nouveau == affiche) {
    return;
  }
  affiche = nouveau;
  ecran.clear();
  ecran.title("ARROSAGE");
  if (manquant != nullptr) {
    ecran.subtitle("Module absent", manquant, STEAMI_LIGHT);
  } else if (arrosage.phase == ALERTE) {
    ecran.subtitle("Réserve vide ?", "Appuyer molette", STEAMI_RED);
  } else {
    ecran.value(niveau, "%", STEAMI_WHITE);
    String texte = "Seuil " + String(seuil) + " %";
    ecran.subtitle(texte.c_str(), TEXTES[arrosage.phase], STEAMI_LIGHT);
  }
  ecran.show();
}

void setup() {
  Serial.begin(115200);  // un module absent y est signalé (J01)
  ecran.begin();
  relais.off();  // le contact a pu rester fermé si la carte a redémarré
}

void loop() {
  float position = molette.position();
  seuil = suivre(seuil, repere, position);
  repere = position;  // NAN : débranchée, elle repartira peut-être d'ailleurs
  float humidite = capteur.moisture();
  const char* manquant = moduleAbsent(humidite, position);
  float mesure = manquant == nullptr ? humidite : NAN;
  unsigned long ecoule = millis() - debut;
  bool appui = molette.wasPressed();
  Arrosage nouveau = decider(arrosage, ecoule, mesure, seuil, appui);
  if (nouveau.phase != arrosage.phase) {
    debut = millis();
  }
  arrosage = nouveau;

  // Un relais qui redémarre ouvre son contact : comparer son état à l'état voulu.
  // L'ordre est aussi envoyé à chaque changement, même si le relais ne répond pas
  // à la question.
  bool voulu = arrosage.phase == DOSE;
  if (voulu != pompe || voulu != relais.isOn()) {
    pompe = voulu;
    if (pompe) {
      relais.on();
    } else {
      relais.off();
    }
  }

  if (!anneau.isConnected()) {
    dessin.nombre = -1;  // à renvoyer quand il revient
  } else {
    Image suivant = image(arrosage.phase, humidite);
    if (suivant.nombre != dessin.nombre || suivant.couleur != dessin.couleur || tours >= RAPPEL) {
      tours = 0;
      dessin = suivant;
      allumer(dessin);
    }
  }

  afficher(manquant, humidite);
  tours++;
  delay(200);
}
