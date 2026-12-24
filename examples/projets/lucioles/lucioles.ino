// Petit projet : des lucioles qui s'accordent.
//
// Chaque carte est une luciole qui s'allume toutes les trois secondes. Lancer
// ce croquis sur deux cartes ou plus, à des moments différents : en moins d'une
// minute, elles clignotent presque ensemble, sans chef.
//
// La règle est la même pour toutes : quand une luciole voit une voisine
// s'allumer, elle avance ou retarde un peu son prochain éclat, pour s'en
// rapprocher par le plus court chemin. Des lucioles d'Asie du Sud-Est
// s'accordent ainsi, par arbres entiers.
//
// Chaque carte annonce par radio le nombre de fois où elle s'est allumée ;
// quand ce nombre change, les autres savent qu'elle vient de briller. L'annonce
// met un tiers de seconde en moyenne à arriver : le croquis en tient compte
// avec RETARD_MS. Seules les voisines assez proches comptent (SIGNAL_MIN).
//
// Pour aller plus loin : changer ELAN, et chronométrer le temps qu'il faut pour
// s'accorder ; ou mettre RETARD_MS à 0, et regarder ce qui arrive.
//
// Matériel : deux cartes ou plus, toutes les révisions, avec la pile radio BLE
// HCI Layer : écran et LED.

#include <SteamiScreen.h>
#include <SteamiLed.h>
#include <SteamiRadio.h>

const long PERIODE_MS = 3000;
const long ECLAT_MS = 400;
const float ELAN = 0.3;      // part de l'écart rattrapée à chaque éclat voisin
const long RETARD_MS = 325;  // ce que l'annonce met à arriver, en moyenne
const int SIGNAL_MIN = -85;  // dBm : en dessous, la voisine est trop loin
const int MAX_VOISINES = 32;

SteamiScreen ecran;
SteamiLed led;
SteamiRadio radio;

struct Voisine {
  String nom;
  int compte;  // le dernier nombre d'éclats qu'elle a annoncé
};

Voisine voisines[MAX_VOISINES];  // toutes celles déjà entendues
int nombreDeVoisines = 0;
int presentes = 0;  // celles que j'entends en ce moment

int eclats = 0;
bool allumee = false;
unsigned long debut;  // heure de mon dernier éclat

void dessiner() {
  int cx = ecran.centerX();
  int cy = ecran.centerY();
  int r = ecran.radius();
  ecran.clear();
  ecran.circle(cx, cy - r / 4, r / 5, STEAMI_DARK, true);  // la tête
  ecran.circle(cx, cy + r / 6, r / 3, allumee ? STEAMI_YELLOW : STEAMI_DARK, true);
  // Les antennes
  ecran.line(cx - r / 10, cy - 2 * r / 5, cx - r / 4, cy - 3 * r / 4);
  ecran.line(cx + r / 10, cy - 2 * r / 5, cx + r / 4, cy - 3 * r / 4);
  char texte[24];
  snprintf(texte, sizeof(texte), "Voisines : %d", presentes);
  ecran.subtitle(texte, presentes > 0 ? STEAMI_GREEN : STEAMI_DARK);
  ecran.show();
}

// Une voisine a brillé il y a RETARD_MS : rapproche mon éclat du sien.
void accorder() {
  long passe = millis() - debut;
  long ecart = RETARD_MS - passe;
  // Le plus court chemin est entre -1500 et 1500 ms. Ajouter une période
  // entière ne change pas le reste, et évite de diviser un nombre négatif.
  ecart = (ecart + PERIODE_MS + PERIODE_MS / 2) % PERIODE_MS - PERIODE_MS / 2;
  debut -= (long)(ELAN * ecart);
}

// La place d'une voisine dans le tableau, ou -1 si elle est nouvelle.
int chercher(const String& nom) {
  for (int i = 0; i < nombreDeVoisines; i++) {
    if (voisines[i].nom == nom) {
      return i;
    }
  }
  return -1;
}

// Retient le compte d'une voisine ; s'il a changé, elle vient de briller.
void noter(const String& nom, int compte) {
  int place = chercher(nom);
  if (place >= 0) {
    if (voisines[place].compte != compte) {
      accorder();
    }
    voisines[place].compte = compte;
  } else if (nombreDeVoisines < MAX_VOISINES) {
    voisines[nombreDeVoisines].nom = nom;
    voisines[nombreDeVoisines].compte = compte;
    nombreDeVoisines++;
  }
}

void ecouterVoisines() {
  String cartes[SteamiRadio::MAX_DEVICES];
  int entendues = radio.devices(cartes, SteamiRadio::MAX_DEVICES, "STeaMi-");
  presentes = 0;
  for (int i = 0; i < entendues; i++) {
    if (radio.hasValue(cartes[i]) && radio.rssi(cartes[i]) >= SIGNAL_MIN) {
      presentes++;
      noter(cartes[i], radio.value(cartes[i]));
    }
  }
}

// Attend sans abandonner la radio.
void attendre(unsigned long duree) {
  unsigned long depart = millis();
  while (millis() - depart < duree) {
    radio.update();
    delay(5);
  }
}

void briller() {
  debut = millis();
  eclats = (eclats + 1) % 1000;
  radio.advertise(eclats);
  allumee = true;
  Serial.print("Éclat ");
  Serial.println(eclats);
  led.on(SteamiLed::GREEN);
  dessiner();
}

void eteindre() {
  allumee = false;
  led.off();
  dessiner();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  radio.listen();
  // Chacune part à un moment différent : la fin du nom, quatre chiffres
  // hexadécimaux, n'est pas la même d'une carte à l'autre.
  String nom = radio.name();
  String fin = nom.substring(7);  // sans « STeaMi- »
  randomSeed(micros() + strtol(fin.c_str(), nullptr, 16));
  debut = millis() - random(0, PERIODE_MS + 1);
  dessiner();
  Serial.print("Luciole ");
  Serial.println(nom);
}

void loop() {
  ecouterVoisines();
  long passe = millis() - debut;
  if (passe >= PERIODE_MS) {
    briller();
  } else if (allumee && passe >= ECLAT_MS) {
    eteindre();
  }
  attendre(20);
}
