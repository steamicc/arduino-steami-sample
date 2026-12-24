// Petit projet : un métronome.
//
// Bat la mesure. A le lance et l'arrête ; haut et bas changent le tempo de 1,
// droite et gauche de 10 ; B choisit 2, 3 ou 4 temps. Le premier temps de
// chaque mesure est plus aigu, avec la LED rouge.
//
// Le prochain battement est calculé à partir du précédent, et non de l'heure
// qu'il est : le temps passé à dessiner ne s'ajoute pas, et le tempo reste
// juste.
//
// Pour aller plus loin : taper le tempo avec un bouton, en mesurant le temps
// entre deux appuis.
//
// Matériel : le buzzer, la LED, l'écran et tous les boutons de la carte, sur
// toutes les révisions.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiLed.h>

SteamiScreen ecran;
SteamiButtons boutons;
SteamiLed led;

int tempo = 100;  // battements par minute
int temps = 4;    // temps par mesure
bool actif = false;
int numero = 0;               // temps en cours, de 0 à temps - 1
unsigned long precedent = 0;  // heure prévue du dernier battement, en ms
unsigned long attente = 0;    // durée jusqu'au battement suivant, en ms

// Un rond par temps, le temps en cours est plein.
void dessinerTemps() {
  int pas = ecran.width() / 10;
  int gauche = ecran.centerX() - (temps - 1) * pas / 2;
  int y = ecran.centerY() + ecran.height() / 5;
  for (int i = 0; i < temps; i++) {
    bool plein = actif && i == numero;
    ecran.circle(gauche + i * pas, y, pas / 4, i == 0 ? STEAMI_RED : STEAMI_YELLOW, plein);
  }
}

void afficher() {
  ecran.clear();
  ecran.title(actif ? "En marche" : "Arrêt");
  ecran.value(tempo, "bpm");
  dessinerTemps();
  ecran.subtitle(actif ? "A : arrêt" : "A : départ");
  ecran.show();
}

void lireTempo() {
  if (boutons.wasPressed(SteamiButton::UP)) {
    tempo += 1;
  }
  if (boutons.wasPressed(SteamiButton::DOWN)) {
    tempo -= 1;
  }
  if (boutons.wasPressed(SteamiButton::RIGHT)) {
    tempo += 10;
  }
  if (boutons.wasPressed(SteamiButton::LEFT)) {
    tempo -= 10;
  }
  tempo = constrain(tempo, 40, 200);
}

void changerMesure() {
  temps = (temps == 4) ? 2 : temps + 1;
  numero = temps - 1;  // le battement suivant sera le premier de la mesure
}

void lancerOuArreter() {
  actif = !actif;
  numero = temps - 1;  // le battement suivant sera le premier de la mesure
  precedent = millis();
  attente = 0;
  led.off();
  Serial.print("Tempo ");
  Serial.print(tempo);
  Serial.print(" à ");
  Serial.print(temps);
  Serial.println(actif ? " temps" : " temps : arrêt");
}

void battre() {
  numero = (numero + 1) % temps;
  precedent += attente;
  attente = 60000 / tempo;
  if (numero == 0) {
    tone(SPEAKER, 1760, 40);
    led.on(SteamiLed::RED);
  } else {
    tone(SPEAKER, 880, 40);
    led.off();
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  afficher();
}

void loop() {
  int ancienTempo = tempo;
  bool change = false;
  lireTempo();
  if (boutons.wasPressed(SteamiButton::B)) {
    changerMesure();
    change = true;
  }
  if (boutons.wasPressed(SteamiButton::A)) {
    lancerOuArreter();
    change = true;
  }
  if (actif && millis() - precedent >= attente) {
    battre();
    change = true;
  }
  if (change || tempo != ancienTempo) {
    afficher();
  }
  delay(5);
}
