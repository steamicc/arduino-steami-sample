// Plante qui a soif Jacdac : l'écran donne un visage à une plante en pot. Il est
// content quand la terre est humide, triste quand elle sèche, avec un bip au
// moment où la plante commence à avoir soif.
//
// Chaque terre donne des valeurs différentes. Pour régler le croquis : appuyer
// sur A quand la terre est sèche, puis arroser, attendre quelques minutes et
// appuyer sur B. Le pourcentage affiché va alors de 0 (la terre sèche
// mémorisée) à 100 (la terre arrosée mémorisée). Le réglage est oublié quand la
// carte s'éteint.
//
// Matériel : le module Moisture Sensor du Climate Action Kit de Forward
// Education, branché sur le connecteur Jacdac de la carte, l'écran, les boutons
// A et B, et le buzzer. Seule la sonde va dans la terre : garder les composants
// et la carte au sec. Sans le module, l'écran le dit.
#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
SteamiButtons boutons;
JacdacMoistureSensor capteur;

const int SOIF = 30;     // en dessous, la plante a soif
const int ARROSEE = 40;  // au-dessus, elle n'a plus soif : l'écart évite d'hésiter entre les deux
const int ABSENT = -1;

float sec = 0;  // l'échelle du capteur, avant le réglage
float mouille = 100;
bool soif = false;
String affiche;  // ce que montre l'écran

// L'humidité sur l'échelle de cette terre : 0 à la mesure de A, 100 à celle de B.
float etalonner(float humidite) {
  if (mouille <= sec) {  // réglage impossible : garder l'échelle du capteur
    return humidite;
  }
  return constrain((humidite - sec) * 100 / (mouille - sec), 0.0f, 100.0f);
}

void afficher(int niveau) {
  String nouveau = String(niveau) + soif;
  if (nouveau == affiche) {
    return;
  }
  affiche = nouveau;
  ecran.clear();
  ecran.title("MA PLANTE");
  if (niveau == ABSENT) {
    ecran.subtitle("Module absent", STEAMI_LIGHT);
  } else {
    ecran.face(soif ? SteamiFace::SAD : SteamiFace::HAPPY, true, soif ? STEAMI_YELLOW : STEAMI_GREEN);
    String pourcent = String(niveau) + " %";
    ecran.subtitle(soif ? "J'ai soif" : "Tout va bien", pourcent.c_str(), STEAMI_LIGHT);
  }
  ecran.show();
}

void setup() {
  Serial.begin(115200);  // un module absent y est signalé (J01)
  ecran.begin();
  boutons.begin();
}

void loop() {
  float humidite = capteur.moisture();
  bool reglerSec = boutons.wasPressed(SteamiButton::A);
  bool reglerMouille = boutons.wasPressed(SteamiButton::B);
  int niveau = ABSENT;
  if (!isnan(humidite)) {
    if (reglerSec) {
      sec = humidite;
      Serial.print("Terre sèche : ");
      Serial.println(sec);
    }
    if (reglerMouille) {
      mouille = humidite;
      Serial.print("Terre arrosée : ");
      Serial.println(mouille);
    }
    niveau = lrintf(etalonner(humidite));
    bool avant = soif;
    soif = niveau < (avant ? ARROSEE : SOIF);
    if (soif && !avant) {
      tone(SPEAKER, 880, 200);
    }
  }
  afficher(niveau);
  delay(200);
}
