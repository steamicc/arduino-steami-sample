// La carte et ses modules Jacdac dans FizziQ : affiche et enregistre dans FizziQ les
// mesures de la carte et des modules Jacdac branchés, sans rien changer au croquis.
// Relier la carte :
//
// - par USB à FizziQ Web (https://fizziqweb.web.app, avec Chrome ou Edge) ;
// - par Bluetooth à l'application FizziQ, où elle s'appelle FizziQ Arduino -STEAMI.
//
// La carte envoie la distance et l'accélération cinq fois par seconde, la
// température, l'humidité et la pression chaque seconde. Un module Jacdac peut être
// branché à tout moment. Il remplace le capteur de la carte qui mesure la même
// grandeur. Avec deux modules de même grandeur, FizziQ montre « Distance » et
// « Distance (1) ».
//
// L'écran donne la liste des noms de FizziQ. Haut et bas choisissent une ligne : en
// dessous s'affichent le module, son identifiant (XA37 par exemple) et sa mesure. Le
// bouton A fait clignoter la LED de ce module, pour le retrouver sur la table. Un
// module débranché garde son nom ; redémarrer la carte pour l'oublier. Le titre
// « CAPTEUR ? » signale un capteur de la carte qui ne répond pas.
//
// FizziQ choisit les noms et les unités : l'humidité du sol y est appelée
// « Humidité » ; la lumière, un aimant, une molette, un curseur ou un pH y sont
// « Analogique », sans unité. L'écran de la carte dit de quel module il s'agit.
//
// Matériel : la carte seule, avec sa pile radio pour le Bluetooth ; en option, des
// modules Jacdac des kits A et B de KittenBot ou du Climate Action Kit de Forward
// Education.

#include <IWatchdog.h>
#include <STM32duinoBLE.h>
#include <SteamiBoard.h>
#include <SteamiButtons.h>
#include <SteamiJacdac.h>
#include <SteamiScreen.h>

#include "capteurs.h"
#include "envoi.h"

const uint32_t PERIODE_MS = 200;  // un tour de mesures
const int TOURS = 5;              // les grandeurs lentes sont lues une fois en cinq tours
const uint32_t GARDE_US = 8000000;  // sans nouvelle du croquis, la carte redémarre après 8 s
const int LIGNES = 4;             // lignes de la liste visibles à la fois

SteamiScreen ecran;
SteamiButtons boutons;
Envoi envoi;
Capteurs capteurs;
int choix = 0;
int tour = 0;
uint32_t prochain = 0;  // millis() du prochain tour de mesures
uint32_t dessine = 0;   // millis() du dernier dessin

// FizziQ Web prend toute ligne qui contient « : » pour une mesure : l'enlever des
// messages de la carte.
void ecrireMessage(const char* message) {
  for (const char* c = message; *c != '\0'; c++) {
    Serial.print(*c == ':' ? ' ' : *c);
  }
  Serial.println();
}

// Le tour où une grandeur lente est lue, pour des envois Bluetooth courts ; -1 : à
// chaque tour.
int tourDe(const Grandeur& grandeur) {
  if (&grandeur == &TEMPERATURE) {
    return 0;
  }
  if (&grandeur == &HUMIDITE) {
    return 1;
  }
  return &grandeur == &PRESSION ? 2 : -1;
}

void centrer(const char* texte, int y, SteamiRgb couleur) {
  int x = (ecran.width() - ecran.textWidth(texte)) / 2;
  ecran.text(texte, x, y * ecran.width() / 128, couleur);
}

void afficher() {
  ecran.clear();
  if (capteurs.capteurAbsent()) {
    ecran.title("CAPTEUR ?", STEAMI_RED);
  } else {
    // Vert : un appareil est relié en Bluetooth
    ecran.title("FIZZIQ", envoi.estConnecte() ? STEAMI_GREEN : STEAMI_WHITE);
  }
  int n = capteurs.nombre();
  if (n > 0) {
    int debut = max(0, min(choix - LIGNES / 2, n - LIGNES));
    char texte[32];
    for (int i = debut; i < min(n, debut + LIGNES); i++) {
      nomAffiche(*capteurs[i].grandeur, capteurs[i].canal, texte, sizeof(texte));
      centrer(texte, 36 + 12 * (i - debut), i == choix ? STEAMI_WHITE : STEAMI_GRAY);
    }
    Capteur& capteur = capteurs[choix];
    centrer(capteur.nom, 90, STEAMI_GREEN);
    if (!capteurs.estBranche(capteur)) {
      centrer("débranché", 102, STEAMI_RED);
    } else if (isnan(capteur.valeur)) {
      centrer("---", 102, STEAMI_GRAY);
    } else {
      snprintf(texte, sizeof(texte), "%ld %s", lroundf(capteur.valeur), capteur.unite);
      centrer(texte, 102, STEAMI_GREEN);
    }
  }
  ecran.show();
  dessine = millis();
}

void mesurer() {
  if (tour == 0) {
    capteurs.chercher();
  }
  for (int i = 0; i < capteurs.nombre(); i++) {
    Capteur& capteur = capteurs[i];
    int sonTour = tourDe(*capteur.grandeur);
    if (sonTour < 0 || sonTour == tour) {
      float valeur = capteurs.mesurer(capteur);
      if (!isnan(valeur)) {
        envoi.envoyer(*capteur.grandeur, valeur, capteur.canal);
      }
    }
  }
  envoi.expedier();
  tour = (tour + 1) % TOURS;
}

void setup() {
  Serial.begin(115200);
  Steami.setLogger(ecrireMessage);
  Jacdac.setLogger(nullptr);  // inutiles ici : l'écran montre les modules présents
  ecran.begin();
  boutons.begin();
  capteurs.begin();
  if (!envoi.begin("STEAMI")) {
    Serial.println("Bluetooth indisponible, vérifier la pile radio");
  }
  prochain = millis();
  // Après plusieurs coupures du Bluetooth, STM32duinoBLE 1.5.0 peut attendre sans fin la
  // réponse d'un appareil déjà parti : le chien de garde redémarre alors la carte.
  IWatchdog.begin(GARDE_US);
}

void loop() {
  IWatchdog.reload();
  envoi.poll();

  int32_t retard = millis() - prochain;
  if (retard >= 0) {
    // Viser l'heure du tour suivant : la durée des mesures ne s'ajoute pas à l'attente.
    prochain = retard > 1000 ? millis() + PERIODE_MS : prochain + PERIODE_MS;
    mesurer();
  }

  int pas = boutons.getPresses(SteamiButton::DOWN) - boutons.getPresses(SteamiButton::UP);
  if (boutons.wasPressed(SteamiButton::A) && choix < capteurs.nombre()) {
    Capteur& capteur = capteurs[choix];
    if (capteur.module != nullptr && capteurs.estBranche(capteur)) {
      capteur.module->identify();
    }
  }
  choix = max(0, min(choix + pas, capteurs.nombre() - 1));
  if (pas != 0 || millis() - dessine >= 1000) {
    afficher();
  }
  delay(5);
}
