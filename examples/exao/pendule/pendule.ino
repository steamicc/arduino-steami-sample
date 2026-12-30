// ExAO : mesurer la période d'un pendule, selon la longueur du fil ou la masse.
//
// D'après la fiche Mesurer le temps au pendule du projet The Dexter Lab (Wiki@LAB),
// CC BY-SA 4.0.
//
// Un aimant est fixé à la masse du pendule ; le module Magnet Sensor est posé là où la
// masse passe au plus bas. Lâcher la masse, puis appuyer sur A : la série compte
// 21 passages de l'aimant, soit 20 demi-périodes (10 périodes, avec deux passages par
// période). L'écran montre le nombre de passages, puis la période en secondes : la durée
// entre le premier et le dernier passage, divisée par 10. Comparer ensuite plusieurs
// longueurs de fil, puis plusieurs masses, en notant à chaque série le numéro d'essai et
// le réglage du pendule : le programme ne les connaît pas.
//
// Le module n'a pas besoin d'être exactement au point le plus bas : à côté, les
// demi-périodes mesurées sont tour à tour plus longues et plus courtes, mais leur somme
// sur un nombre entier de périodes reste juste.
//
// A pendant une série l'arrête. Si aucun aimant ne passe pendant 5 secondes en pleine
// série (pendule arrêté, ou qui ne passe plus assez près), elle est annulée. L'écran le
// dit, et rien n'est écrit. Si le module est débranché, l'écran indique « Capteur
// absent » ; au rebranchement, la série recommence seule au premier passage. Un
// débranchement de moins de 2 secondes environ n'est pas vu et peut fausser la mesure :
// refaire la série.
//
// Un passage manqué, ou signalé deux fois, fausserait la période : le programme compare
// la durée de chaque aller-retour à celle du précédent, et annule la série (« Passage
// manqué ») si l'une dépasse l'autre de plus de 20 %. Il ne voit pas tout : tout au
// début ou tout à la fin de la série, un tel passage peut lui échapper si l'aimant est
// loin du point le plus bas. Le nombre 20 n'est pas affiché : dessiner l'écran à ce
// moment pourrait retarder la lecture du dernier passage.
//
// Chaque série complète est écrite dans le fichier du disque USB de la carte,
// PENDULE.CSV, et sur la console série (115200 bauds) : essai;passages;periode_s (les
// essais sont numérotés depuis le démarrage). La puce de la carte ne garde qu'un seul
// fichier, partagé avec les autres programmes : si un autre fichier est là, l'écran le
// dit (B l'efface, A continue sans fichier). Les nouveaux essais s'ajoutent à la suite,
// même après un redémarrage (une ligne vide sépare deux démarrages) ; pour repartir d'un
// fichier vide, tenir le bouton B pendant le démarrage jusqu'au message « Effacement ».
// Le fichier est limité à 16 000 octets, de l'ordre de 1 200 séries ; ensuite, l'écran
// indique « fichier plein ». Pour voir le fichier sur le lecteur STEAMI, débrancher le
// câble USB, et aussi la batterie si elle est branchée, puis rebrancher (le bouton Reset
// ne suffit pas). Sans fichier (pas de disque, écriture refusée, ou choix « sans
// fichier »), l'écran indique « sans fichier ». Dans les deux cas, les séries
// continuent, visibles sur la console.
//
// Ce que le programme suppose : le module signale chaque passage de l'aimant une seule
// fois, et l'aimant s'éloigne assez pour ne plus être vu entre deux passages. Une
// période deux fois trop courte ou deux fois trop longue vient sans doute de là :
// vérifier que le nombre affiché augmente de un à chaque passage, et changer au besoin
// la distance ou le sens de l'aimant. L'exactitude de la mesure reste à vérifier : les
// trois décimales affichées ne la garantissent pas.
//
// Matériel : la carte, le module Magnet Sensor du kit Jacdac A de KittenBot, branché sur
// le connecteur Jacdac de la carte, un aimant, un fil, une masse et un support.
//
// Fichiers à garder ensemble : releve.h et releve.cpp doivent rester dans le dossier du
// croquis, à côté de pendule.ino ; sans eux, il ne compile pas.
//
// Même programme en MicroPython : exao/pendule de micropython-steami-sample. Le fichier
// d'un langage se continue dans l'autre.

#include <SteamiButtons.h>
#include <SteamiJacdac.h>
#include <SteamiScreen.h>

#include "releve.h"

const int PERIODES = 10;                // périodes par série
const int PASSAGES = 2 * PERIODES + 1;  // toujours un nombre entier de périodes
const uint32_t ABSENCE_MS = 5000;       // sans passage pendant cette durée : série annulée
const float ECART_MAX = 1.2;  // entre deux allers-retours ; au-delà, un passage est faux
const uint32_t PAUSE_MS = 2;

SteamiScreen ecran;
SteamiButtons boutons;
JacdacMagnetSensor capteur;
Recorder releve(ecran, boutons);

uint32_t instants[PASSAGES];  // heure de chaque passage de la série, en ms
int essai = 1;

// La période en secondes, entre deux instants en ms (passages les compte tous les deux).
float periode(uint32_t premier, uint32_t dernier, int passages) {
  return 2.0f * (dernier - premier) / (passages - 1) / 1000;
}

// Compare les deux derniers allers-retours ; faux si un passage manque ou compte double.
// Un aller-retour (deux passages plus tôt) dure une période, où que soit l'aimant.
bool reguliers(const uint32_t* heures, int passages) {
  if (passages < 4) {
    return true;
  }
  uint32_t a = heures[passages - 1] - heures[passages - 3];
  uint32_t b = heures[passages - 2] - heures[passages - 4];
  return max(a, b) <= ECART_MAX * min(a, b);
}

// Une page de l'écran (14 caractères au plus par ligne, 13 sur la dernière).
void afficher(const char* valeur, const char* detail, const char* action,
              const char* unite = nullptr) {
  ecran.clear();
  ecran.title("Pendule");
  ecran.value(valeur, unite);
  ecran.subtitle(detail, action);
  ecran.show();
}

void afficherCompte(int passages) {
  char texte[16];
  snprintf(texte, sizeof(texte), "%d/%d", passages, PASSAGES);
  afficher(texte, "passages", "A : arrêter");
}

// Dit pourquoi la série s'arrête ; rend toujours faux.
bool abandonner(const char* message) {
  Serial.println(message);
  afficher("--", message, "A : démarrer");
  return false;
}

// Attend le module Jacdac ; rend faux si A arrête la série.
bool attendreCapteur() {
  afficher("--", "Capteur absent", "A : arrêter");
  while (!capteur.isConnected()) {
    if (boutons.wasPressed(SteamiButton::A)) {
      return false;
    }
    delay(PAUSE_MS * 10);
  }
  return true;
}

// Compte les passages et garde leurs heures dans instants ; rend faux si abandon.
bool compter() {
  int passages = 0;
  afficherCompte(passages);
  capteur.wasDetected();  // oublie un passage d'avant, ou arrivé pendant l'affichage
  while (passages < PASSAGES) {
    if (boutons.wasPressed(SteamiButton::A)) {
      return abandonner("Série arrêtée");
    }
    if (!capteur.isConnected()) {
      if (!attendreCapteur()) {
        return abandonner("Série arrêtée");
      }
      passages = 0;
      afficherCompte(passages);
      capteur.wasDetected();
    } else if (capteur.wasDetected()) {
      instants[passages] = millis();
      passages++;
      if (!reguliers(instants, passages)) {
        return abandonner("Passage manqué");
      }
      // L'affichage peut durer plus que le temps jusqu'au passage suivant, si l'aimant
      // est loin du point le plus bas. Seuls le premier et le dernier instant comptent :
      // ne rien dessiner juste avant le dernier.
      if (passages != PASSAGES - 1) {
        afficherCompte(passages);
      }
    } else if (passages > 0 && millis() - instants[passages - 1] >= ABSENCE_MS) {
      return abandonner("Série annulée");
    }
    delay(PAUSE_MS);
  }
  return true;
}

// Écrit et affiche la période d'une série complète.
void noter() {
  char texte[16];
  char ligne[40];
  char numero[20];
  formatNumber(periode(instants[0], instants[PASSAGES - 1], PASSAGES), 3, texte);
  snprintf(ligne, sizeof(ligne), "%d;%d;%s", essai, PASSAGES, texte);
  bool ecrit = releve.record(ligne);
  boutons.wasPressed(SteamiButton::A);  // un appui pendant l'écriture ne relance pas de série
  snprintf(numero, sizeof(numero), "essai %d", essai);
  const char* detail = numero;
  if (!ecrit) {
    detail = releve.full() ? "fichier plein" : "sans fichier";
  }
  afficher(texte, detail, "A : démarrer", "s");
  essai++;
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  releve.begin("PENDULE", "essai;passages;periode_s");
  capteur.isConnected();  // cherche le module (0,6 s) avant le premier appui sur A
  boutons.wasPressed(SteamiButton::A);
  afficher("--", "Lâcher, puis", "A : démarrer");
}

void loop() {
  if (boutons.wasPressed(SteamiButton::A) && compter()) {
    noter();
  }
  delay(PAUSE_MS * 10);
}
