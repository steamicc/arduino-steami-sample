// ExAO : comparer des isolants : lequel garde le mieux la chaleur d'une maison miniature ?
//
// D'après la fiche Réduire sa consommation d'énergie du projet The Dexter Lab (Wiki@LAB),
// CC BY-SA 4.0.
//
// La maison est une boîte à chaussures, avec une bouteille d'eau tiède dedans. Un module
// Env Sensor est dans la maison, sans toucher la bouteille ; un second, facultatif, mesure
// la température de la pièce. Faire une série de 30 minutes sans isolant, puis une par
// isolant (ou une avec la fenêtre ouverte à la main), toujours avec la même quantité d'eau
// à la même température de départ. Entre deux séries, sortir la bouteille et laisser la
// boîte ouverte jusqu'à ce qu'elle revienne à la température de la pièce.
//
// Le module mesure l'air de la maison, pas l'eau : la température monte d'abord, pendant
// 10 à 20 minutes environ, puis ne baisse que très lentement. Comparer donc l'écart entre
// dedans et dehors au même moment de chaque série, par exemple à 30 minutes : la maison la
// mieux isolée garde le plus grand écart.
//
// L'écran montre en grand la température dedans, puis celle de dehors. A démarre une
// série : une mesure tout de suite, puis une toutes les 10 secondes (PERIODE_S). L'écran
// indique alors l'écart entre dedans et dehors, et la durée. Un nouvel appui sur A arrête
// la série ; le suivant démarre une autre série, dont le temps repart de 0.
//
// Quel module est dedans ? À l'arrêt, tenir un module dans la main : la température de sa
// place monte. Si c'est la mauvaise, un appui bref sur B échange les deux modules (pendant
// une série, B ne fait rien). Ensuite, chaque module garde sa place, même débranché puis
// rebranché. À chaque démarrage de la carte, vérifier de nouveau et refaire l'échange s'il
// le faut. Pour remplacer un module par un autre, redémarrer la carte.
//
// Avec un seul module, il est dedans, et la case de dehors reste vide dans le fichier :
// noter la température de la pièce avec un thermomètre, au début et à la fin de chaque
// série.
//
// Chaque mesure est écrite dans le fichier du disque USB de la carte, ISOLE.CSV, et sur la
// console série (115200 bauds) : serie;temps_s;dedans_c;dehors_c (secondes depuis le début
// de la série, températures en °C). Noter à part l'isolant de chaque série. La puce de la
// carte ne garde qu'un seul fichier, partagé avec les autres programmes : si un autre
// fichier est là, l'écran le dit (B l'efface, A continue sans fichier). Après un
// redémarrage, les séries s'ajoutent à la suite, avec le numéro suivant, après une ligne
// vide. Pour repartir d'un fichier vide, tenir le bouton B pendant le démarrage jusqu'au
// message « Effacement ». Pour voir le fichier sur le lecteur STEAMI, débrancher le câble
// USB, et aussi la batterie si elle est branchée, puis rebrancher (le bouton Reset ne
// suffit pas).
//
// Le fichier est limité à 16 000 octets : cinq séries de 30 minutes avec deux modules, sept
// avec un seul. Pour des séries plus longues, augmenter PERIODE_S. Quand le fichier est
// plein, le titre indique « Fichier plein » : les mesures continuent sur la console
// seulement. Copier le fichier, puis l'effacer avec B au démarrage. « Sans fichier » (pas
// de disque, écriture refusée, ou choix « sans fichier ») : les mesures sont aussi sur la
// console ; après une écriture refusée, le programme essaie de nouveau à la mesure
// suivante.
//
// Module débranché : l'écran affiche « -- », et les mesures reprennent seules au
// rebranchement. Sans réponse du module de dedans, le programme essaie de nouveau toutes
// les 2 secondes, pendant 6 secondes environ : la ligne porte alors le temps réel de la
// mesure (12 au lieu de 10, par exemple). Ensuite, cette mesure manque dans le fichier.
// Sans réponse de celui de dehors, seule sa case reste vide.
//
// Matériel : la carte (toutes les révisions), un ou deux modules Env Sensor du kit Jacdac B
// de KittenBot, branchés sur le connecteur Jacdac de la carte, une boîte à chaussures, une
// bouteille bien fermée, de l'eau tiède et des isolants. Garder la carte hors de la boîte,
// et l'eau loin de la carte et des modules.
//
// Bibliothèque STeaMi 0.85.5 ou plus récente : avec une version plus ancienne, un vrai
// module Env Sensor ne donne aucune mesure, et l'écran garde « -- ».
//
// Fichiers à garder ensemble : releve.h et releve.cpp doivent rester dans le dossier du
// croquis, à côté de isolation-maquette.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/isolation-maquette de micropython-steami-sample. Le
// fichier d'un langage se continue dans l'autre.

#include <SteamiButtons.h>
#include <SteamiJacdac.h>
#include <SteamiScreen.h>

#include <utility>

#include "releve.h"

const uint32_t PERIODE_S = 10;       // une mesure écrite toutes les 10 secondes
const uint32_t AFFICHAGE_MS = 2000;  // une lecture toutes les 2 secondes, et à chaque mesure prévue
const uint32_t ESSAIS_MS = 5000;     // sans réponse à l'instant prévu : dernier essai après ce temps
const uint32_t PAUSE_MS = 20;

const int DEDANS = 0;
const int DEHORS = 1;

SteamiScreen ecran;
SteamiButtons boutons;
Recorder releve(ecran, boutons);
JacdacEnvSensor capteurs[2] = {JacdacEnvSensor(0), JacdacEnvSensor(1)};

String places[2];             // les identifiants des modules de dedans et de dehors
float mesures[2];             // leurs températures, en °C ; NAN sans réponse
float precedentes[2];         // la dernière température rendue par chacun, même ignorée
char pageMontree[120] = "";  // les textes déjà à l'écran

int serie = 1;
bool enCours = false;
uint32_t faites = 0;     // mesures de la série
uint64_t tempsMs = 0;    // depuis le début de la série
uint64_t echeance = 0;   // de la prochaine mesure
bool attendue = false;   // la mesure prévue n'a pas encore eu de réponse, on essaie de nouveau
uint32_t avant = 0;      // le tour précédent
uint32_t lecture = 0;    // la dernière lecture des modules

// Le numéro de série d'une ligne du fichier ; 0 pour une ligne vide, ou coupée par une panne
// de courant.
int numeroDeSerie(const char* ligne) {
  int separateurs = 0;
  for (const char* c = ligne; *c != '\0'; c++) {
    separateurs += *c == ';';
  }
  const size_t chiffres = strspn(ligne, "0123456789");
  if (separateurs != 3 || chiffres == 0 || ligne[chiffres] != ';') {
    return 0;
  }
  return atoi(ligne);
}

// Le numéro de la dernière série du fichier ; 0 s'il n'y en a pas.
int derniereSerie() {
  if (!releve.ready()) {
    return 0;
  }
  // Les deux derniers secteurs du fichier : le dernier peut ne contenir qu'un bout de ligne.
  static char fin[2 * FILE_SECTOR_BYTES + 1];
  const uint16_t dernier = (releve.size() - 1) / FILE_SECTOR_BYTES;
  size_t longueur = 0;
  for (uint16_t secteur = dernier > 0 ? dernier - 1 : 0; secteur <= dernier; secteur++) {
    if (!readFileSector(secteur, reinterpret_cast<uint8_t*>(fin) + longueur)) {
      return 0;
    }
    longueur += FILE_SECTOR_BYTES;
  }
  fin[longueur] = '\0';
  fin[strcspn(fin, "\xFF")] = '\0';  // 0xFF : après la fin du fichier

  int numero = 0;
  char* ligne = strchr(fin, '\n');  // sans la première : l'en-tête, ou une ligne coupée
  while (ligne != nullptr) {
    ligne++;
    char* suivante = strchr(ligne, '\n');
    if (suivante != nullptr) {
      *suivante = '\0';
    }
    const int trouve = numeroDeSerie(ligne);
    if (trouve > 0) {
      numero = trouve;
    }
    ligne = suivante;
  }
  return numero;
}

// Lit les températures de dedans et de dehors ; NAN pour un module qui ne répond pas.
//
// Les places suivent l'identifiant des modules : après un débranchement, la bibliothèque
// peut donner à un objet JacdacEnvSensor le module de l'autre.
void lire() {
  mesures[DEDANS] = NAN;
  mesures[DEHORS] = NAN;
  for (JacdacEnvSensor& capteur : capteurs) {
    const float temperature = capteur.temperature();
    const String module = capteur.deviceId();
    if (module.length() == 0) {
      continue;
    }
    int place = DEDANS;  // la sienne, ou la première encore libre
    while (place <= DEHORS && places[place].length() > 0 && places[place] != module) {
      place++;
    }
    if (place > DEHORS) {
      continue;  // un troisième module
    }
    places[place] = module;
    if (isnan(temperature)) {
      continue;
    }
    // Un module qui vient de redémarrer peut encore dormir et rendre 0 : ignorer un 0
    // soudain. S'il est vrai, la lecture suivante le confirme.
    if (temperature != 0 || fabsf(precedentes[place]) < 1) {
      mesures[place] = temperature;
    }
    precedentes[place] = temperature;
  }
}

// Échange les places des deux modules.
void echanger() {
  std::swap(places[DEDANS], places[DEHORS]);
  std::swap(mesures[DEDANS], mesures[DEHORS]);
  std::swap(precedentes[DEDANS], precedentes[DEHORS]);
}

// La température avec un chiffre après la virgule, ou « -- » (16 octets au moins).
const char* texte(float temperature, char* resultat) {
  if (isnan(temperature)) {
    return strcpy(resultat, "--");
  }
  formatNumber(temperature, 1, resultat);
  if (strcmp(resultat, "-0.0") == 0) {
    strcpy(resultat, "0.0");
  }
  return resultat;
}

void ecrireDuree(unsigned long secondes, char* resultat, size_t taille) {
  const unsigned long minutes = secondes / 60;
  if (minutes == 0) {
    snprintf(resultat, taille, "%lu s", secondes);
  } else if (minutes < 60) {
    snprintf(resultat, taille, "%lu min %02lu s", minutes, secondes % 60);
  } else {
    snprintf(resultat, taille, "%lu h %02lu min", minutes / 60, minutes % 60);
  }
}

// Redessine l'écran, seulement si quelque chose a changé (14 caractères au plus par ligne, 13 sur
// la dernière).
void afficher() {
  char nombre[16];
  char titre[24] = "Isolation";
  if (releve.full()) {
    strcpy(titre, "Fichier plein");
  } else if (!releve.ready()) {
    strcpy(titre, "Sans fichier");
  } else if (enCours) {
    snprintf(titre, sizeof(titre), "Série %d", serie);
  }
  char detail[32];
  if (enCours && !isnan(mesures[DEDANS]) && !isnan(mesures[DEHORS])) {
    snprintf(detail, sizeof(detail), "Écart %s °C",
             texte(mesures[DEDANS] - mesures[DEHORS], nombre));
  } else {
    snprintf(detail, sizeof(detail), "Dehors %s", texte(mesures[DEHORS], nombre));
  }
  char action[32] = "A : démarrer";
  if (enCours) {
    ecrireDuree(tempsMs / 1000, action, sizeof(action));
  }
  const bool deuxModules = places[DEHORS].length() > 0;
  const char* echange = !enCours && deuxModules ? "B : échanger" : nullptr;
  texte(mesures[DEDANS], nombre);

  char page[sizeof(pageMontree)];
  snprintf(page, sizeof(page), "%s|%s|%s|%s|%s", titre, nombre, detail,
           echange != nullptr ? echange : "", action);
  if (strcmp(page, pageMontree) == 0) {
    return;
  }
  strcpy(pageMontree, page);
  ecran.clear();
  ecran.title(titre);
  ecran.value(nombre, isnan(mesures[DEDANS]) ? nullptr : "°C", SteamiAt::CENTER, "Dedans");
  if (echange != nullptr) {
    ecran.subtitle(detail, echange, action);
  } else {
    ecran.subtitle(detail, action);
  }
  ecran.show();
}

// Écrit une ligne : la série, le temps et les deux températures.
void enregistrer() {
  char dedans[16];
  char dehors[16] = "";
  char ligne[64];
  texte(mesures[DEDANS], dedans);
  if (!isnan(mesures[DEHORS])) {
    texte(mesures[DEHORS], dehors);
  }
  snprintf(ligne, sizeof(ligne), "%d;%lu;%s;%s", serie,
           static_cast<unsigned long>(tempsMs / 1000), dedans, dehors);
  releve.retry();  // après une écriture refusée : un nouvel essai par mesure
  releve.record(ligne);
}

// A démarre ou arrête une série.
void changerDeSerie() {
  enCours = !enCours;
  if (enCours) {
    if (faites > 0) {
      serie++;
    }
    faites = 0;
    tempsMs = 0;
    echeance = 0;
    attendue = false;
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  releve.begin("ISOLE", "serie;temps_s;dedans_c;dehors_c");
  serie = derniereSerie() + 1;
  precedentes[DEDANS] = 99;  // aucune : un premier 0 est à confirmer
  precedentes[DEHORS] = 99;
  lire();  // la recherche des modules (0,6 s) se fait ici, avant l'appui sur A
  boutons.wasPressed(SteamiButton::A);  // un appui pendant le démarrage ne compte pas
  boutons.wasPressed(SteamiButton::B);
  afficher();
  avant = lecture = millis();
}

void loop() {
  const uint32_t maintenant = millis();
  // Additionner de petits écarts : le temps reste juste même quand millis() repart de 0.
  tempsMs += maintenant - avant;
  avant = maintenant;

  // Lire les deux boutons à chaque tour : un appui ignoré ne ressort pas plus tard.
  const bool appuiA = boutons.wasPressed(SteamiButton::A);
  const bool appuiB = boutons.wasPressed(SteamiButton::B);
  if (appuiA) {
    changerDeSerie();
    afficher();
  } else if (appuiB && !enCours && places[DEHORS].length() > 0) {
    echanger();
    afficher();
  }

  const bool prevue = enCours && tempsMs >= echeance;
  if ((prevue && !attendue) || maintenant - lecture >= AFFICHAGE_MS) {
    lecture = maintenant;
    lire();
    if (prevue) {
      const bool muet = isnan(mesures[DEDANS]);
      attendue = muet && tempsMs - echeance < ESSAIS_MS;
      if (!attendue) {
        const uint32_t periodeMs = PERIODE_S * 1000;  // un retard ne décale pas les suivantes
        echeance = (tempsMs / periodeMs + 1) * periodeMs;
      }
      if (!muet) {
        faites++;
        enregistrer();
      }
    }
    afficher();
  }
  delay(PAUSE_MS);
}
