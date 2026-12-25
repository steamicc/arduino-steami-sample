// Canne vibrante Jacdac : se diriger les yeux fermés. Plus l'obstacle est
// proche, plus les vibrations sont rapprochées et fortes. Au-delà de 150 cm,
// rien ; à moins de 20 cm, presque continu. L'écran montre la distance et une
// jauge à la personne qui guide. Le bouton A met en pause (un bip), puis
// reprend (un bip aigu). Sonar ou vibreur absent : deux bips graves toutes les
// 2 secondes, et l'écran le dit. Le silence ne doit pas faire croire que la
// voie est libre.
//
// C'est un jeu à faire à deux, dans une pièce dégagée et avec un guide, pas une
// aide pour de vrais déplacements : le sonar peut manquer un obstacle mou, fin
// ou de biais.
//
// Matériel : le module Sonar Sensor du Climate Action Kit de Forward Education
// et le module Haptic Output du kit Jacdac B de KittenBot, branchés sur le
// connecteur Jacdac de la carte, l'écran, le bouton A et le buzzer. Tenir le
// sonar pointé vers l'avant, et le vibreur dans la main.
//
// Alimentation : par le connecteur Jacdac ; la bibliothèque ne demande le
// module Power pour aucun de ces deux modules.
//
// Bibliothèque : SteamiJacdac, avec SteamiScreen et SteamiButtons (paquet
// STeaMi).
//
// Pas encore essayé avec les vrais modules.
#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
SteamiButtons boutons;
JacdacSonarSensor capteur;
JacdacHaptic vibreur;

const float LOIN = 150;              // cm : au-delà, pas de vibration
const float PRES = 20;               // cm : en dessous, presque continu
const int IMPULSION = 80;            // ms : durée d'une vibration
const int INTERVALLE_CONTINU = 90;   // ms d'un début de vibration au suivant, sous PRES
const int INTERVALLE_PRES = 160;     // ms, à la distance PRES
const int INTERVALLE_LOIN = 900;     // ms, à la distance LOIN
const int FORCE_LOIN = 40;           // %, à la distance LOIN ; 100 % à la distance PRES
const int PAS_ECRAN = 5;             // cm : la distance affichée ne change pas pour moins
const uint32_t REDESSIN_MS = 300;    // pas plus d'un dessin de l'écran dans ce temps
const uint32_t ALARME_MS = 2000;     // module absent : deux bips graves à chaque fois
const uint32_t ECART_BIPS = 250;     // ms entre les deux bips
const int NOTE_GRAVE = 220;          // Hz
const int AUCUNE = -1;               // pas de distance à afficher

bool enPause = false;
int affichee = AUCUNE;  // la distance à l'écran
String ecrit;           // ce que montre l'écran
uint32_t derniere = 0 - (uint32_t)INTERVALLE_LOIN;  // début de la dernière vibration
uint32_t alarme = 0 - ALARME_MS;  // premier bip de la dernière alarme ; prête dès le départ
bool secondBip = false;
uint32_t dessine = 0 - REDESSIN_MS;

// L'intervalle (ms) et la force (%) des vibrations ; false pour ne pas vibrer.
bool rythme(float distance, int &intervalle, int &force) {
  if (isnan(distance) || distance > LOIN) {  // NAN : pas de mesure
    return false;
  }
  if (distance < PRES) {
    intervalle = INTERVALLE_CONTINU;
    force = 100;
    return true;
  }
  float part = (distance - PRES) / (LOIN - PRES);  // 0 tout près, 1 au loin
  intervalle = lrintf(INTERVALLE_PRES + part * (INTERVALLE_LOIN - INTERVALLE_PRES));
  force = lrintf(100 - part * (100 - FORCE_LOIN));
  return true;
}

// La distance à afficher ; ancienne est celle qui est à l'écran (AUCUNE : aucune).
int palier(int ancienne, float distance) {
  if (isnan(distance)) {
    return AUCUNE;
  }
  if (ancienne != AUCUNE && fabsf(distance - ancienne) < PAS_ECRAN) {
    return ancienne;
  }
  return lrintf(distance / PAS_ECRAN) * PAS_ECRAN;
}

void afficher(int distance, const char *message) {
  ecran.clear();
  ecran.title("CANNE");
  if (distance != AUCUNE && distance <= LOIN) {
    SteamiRgb couleur = STEAMI_GREEN;
    if (distance <= PRES) {
      couleur = STEAMI_RED;
    } else if (distance <= LOIN / 2) {
      couleur = STEAMI_YELLOW;
    }
    ecran.value(distance, "cm", couleur);
    ecran.bar(LOIN - distance, LOIN, couleur);
  } else if (message == nullptr) {
    message = "Rien à 150 cm";
  }
  if (message != nullptr) {
    ecran.subtitle(message, STEAMI_LIGHT);
  }
  ecran.show();
}

void setup() {
  Serial.begin(115200);  // un module absent y est signalé (J01)
  ecran.begin();
  boutons.begin();
}

void loop() {
  if (boutons.wasPressed(SteamiButton::A)) {
    enPause = !enPause;
    secondBip = false;
    vibreur.vibrate(0);
    tone(SPEAKER, enPause ? 880 : 1320, 100);
  }
  float distance = capteur.distance();
  bool sonarAbsent = isnan(distance);
  bool vibreurAbsent = !vibreur.isConnected();
  uint32_t maintenant = millis();
  const char *message = nullptr;
  if (enPause) {
    message = "Pause : A";
  } else if (sonarAbsent || vibreurAbsent) {
    message = sonarAbsent ? "Sonar absent" : "Vibreur absent";
    if (maintenant - alarme >= ALARME_MS) {
      tone(SPEAKER, NOTE_GRAVE, 120);
      alarme = maintenant;
      secondBip = true;
    } else if (secondBip && maintenant - alarme >= ECART_BIPS) {
      tone(SPEAKER, NOTE_GRAVE, 120);
      secondBip = false;
    }
  } else {
    int intervalle;
    int force;
    // Comparé à l'intervalle du moment : un obstacle qui approche agit tout de suite.
    if (rythme(distance, intervalle, force) && maintenant - derniere >= (uint32_t)intervalle) {
      vibreur.vibrate(IMPULSION, force);
      derniere = maintenant;
    }
  }
  affichee = enPause ? AUCUNE : palier(affichee, distance);
  String nouveau = String(affichee) + (message == nullptr ? "" : message);
  if (nouveau != ecrit && maintenant - dessine >= REDESSIN_MS) {
    ecrit = nouveau;
    dessine = maintenant;
    afficher(affichee, message);
  }
  delay(20);
}
