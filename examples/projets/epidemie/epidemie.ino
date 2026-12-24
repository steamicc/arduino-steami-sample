// Petit projet : simuler une épidémie par radio.
//
// Chaque carte est une personne. Lancer ce croquis sur toutes les cartes de la
// classe, puis appuyer sur A sur une seule : elle tombe malade. Une carte saine
// proche d'une carte malade a chaque seconde une chance sur dix de l'attraper.
// Une carte malade guérit après vingt secondes et ne peut plus l'attraper.
//
// Les couleurs : vert, saine ; rouge, malade ; bleu, guérie. B vaccine : la
// carte passe directement au bleu. MENU la rend saine.
//
// En se promenant dans la salle, observer ce qui change quand on s'éloigne, ou
// quand la moitié de la classe est vaccinée. Le moniteur série donne, chaque
// seconde, le nombre de cartes de chaque sorte autour de soi, seize au plus.
//
// Pour aller plus loin : changer RISQUE ou DUREE_S, et comparer les nombres.
//
// Matériel : deux cartes ou plus, toutes les révisions, avec la pile radio BLE
// HCI Layer : écran et boutons.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiRadio.h>

const int SAINE = 0;
const int MALADE = 1;
const int GUERIE = 2;
const char* NOMS[3] = {"Saine", "Malade", "Guérie"};
const char* ANNONCES[3] = {"saine", "malade", "guérie"};
const SteamiRgb COULEURS[3] = {STEAMI_GREEN, STEAMI_RED, STEAMI_BLUE};

const float RISQUE = 0.1;  // par seconde et par carte malade proche
const int DUREE_S = 20;
const int SIGNAL_MIN = -80;  // dBm : en dessous, la carte malade est trop loin

SteamiScreen ecran;
SteamiButtons boutons;
SteamiRadio radio;

int etat = SAINE;
int secondes = 0;        // depuis le dernier changement d'état
int nombres[3];          // cartes entendues, de chaque sorte
unsigned long derniere;  // heure du dernier compte
bool hasardMelange = false;

void devenir(int nouvelEtat) {
  etat = nouvelEtat;
  secondes = 0;
  radio.advertise(etat);
  Serial.print("Je suis ");
  Serial.println(ANNONCES[etat]);
}

// Un point par carte entendue, en haut, de sa couleur. Nombreux, ils se serrent.
void dessinerVoisines() {
  int r = ecran.radius();
  int total = nombres[SAINE] + nombres[MALADE] + nombres[GUERIE];
  float ecart = r / (float)max(14, 5 * total / 3);
  int rayon = min(r / 20.0f, ecart);
  int place = 0;
  for (int sorte = 0; sorte < 3; sorte++) {
    for (int i = 0; i < nombres[sorte]; i++) {
      int x = ecran.centerX() + (int)((2 * place - total + 1) * ecart);
      ecran.circle(x, ecran.centerY() - 3 * r / 4, rayon, COULEURS[sorte], true);
      place++;
    }
  }
}

void afficher() {
  ecran.clear();
  ecran.circle(ecran.centerX(), ecran.centerY(), 6 * ecran.radius() / 10, COULEURS[etat], true);
  ecran.text(NOMS[etat]);
  if (etat == MALADE) {
    char reste[16];
    snprintf(reste, sizeof(reste), "%d s", DUREE_S - secondes);
    ecran.subtitle(reste);
  }
  dessinerVoisines();
  ecran.show();
}

// Tire au sort : vrai si la carte malade d'à côté transmet la maladie.
bool attraper() {
  if (!hasardMelange) {
    randomSeed(micros());  // l'instant de la rencontre change à chaque fois
    hasardMelange = true;
  }
  return random(32768) / 32768.0f < RISQUE;
}

// Compte les cartes de chaque sorte, et risque d'attraper la maladie.
void ecouterVoisines() {
  for (int sorte = 0; sorte < 3; sorte++) {
    nombres[sorte] = 0;
  }
  String cartes[SteamiRadio::MAX_DEVICES];
  int entendues = radio.devices(cartes, SteamiRadio::MAX_DEVICES, "STeaMi-");
  for (int i = 0; i < entendues; i++) {
    if (!radio.hasValue(cartes[i])) {
      continue;
    }
    int sorte = radio.value(cartes[i]);
    if (sorte < SAINE || sorte > GUERIE) {
      continue;  // cette carte fait autre chose
    }
    nombres[sorte]++;
    bool proche = radio.rssi(cartes[i]) >= SIGNAL_MIN;
    if (etat == SAINE && sorte == MALADE && proche && attraper()) {
      devenir(MALADE);
    }
  }
}

void ecrireNombres() {
  Serial.print("saines: ");
  Serial.print(nombres[SAINE]);
  Serial.print(" malades: ");
  Serial.print(nombres[MALADE]);
  Serial.print(" gueries: ");
  Serial.println(nombres[GUERIE]);
}

// Attend sans abandonner la radio.
void attendre(unsigned long duree) {
  unsigned long debut = millis();
  while (millis() - debut < duree) {
    radio.update();
    delay(5);
  }
}

// Un appui sur ce bouton change l'état de la carte.
void lireBouton(SteamiButton bouton, int nouvelEtat) {
  if (boutons.wasPressed(bouton)) {
    devenir(nouvelEtat);
    afficher();
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  radio.listen();
  devenir(SAINE);
  afficher();
  derniere = millis();
}

void loop() {
  lireBouton(SteamiButton::A, MALADE);
  lireBouton(SteamiButton::B, GUERIE);
  lireBouton(SteamiButton::MENU, SAINE);

  if (millis() - derniere >= 1000) {
    derniere = millis();
    secondes++;
    ecouterVoisines();
    if (etat == MALADE && secondes >= DUREE_S) {
      devenir(GUERIE);
    }
    ecrireNombres();
    afficher();
  }
  attendre(50);
}
