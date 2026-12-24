// Petit projet : une respiration guidée.
//
// Un cercle grandit pendant qu'on inspire, s'arrête, puis rétrécit pendant
// qu'on souffle. Suivre son rythme quelques minutes aide à se calmer. A met en
// pause.
//
// La taille du cercle suit la part du temps écoulé dans l'étape, entre 0 et 1 :
// elle ne dépend pas de la vitesse du dessin.
//
// Pour aller plus loin : changer les durées (le souffle est plus long que
// l'inspiration), ou compter les respirations d'une minute.
//
// Matériel : l'écran et le bouton A de la carte, sur toutes les révisions.

#include <SteamiScreen.h>
#include <SteamiButtons.h>

SteamiScreen ecran;
SteamiButtons boutons;

struct Etape {
  const char* nom;
  unsigned long duree;  // en ms
  float depart;         // taille du cercle au début, de 0 à 1
  float arrivee;        // taille du cercle à la fin
};

const Etape ETAPES[] = {
  {"Inspire", 4000, 0, 1},
  {"Bloque", 2000, 1, 1},
  {"Souffle", 6000, 1, 0},
};

int compte = 0;  // respirations terminées

// La taille va de 0 (petit cercle) à 1 (grand cercle).
void dessinerCercle(const char* texte, float taille) {
  int petit = ecran.radius() / 3;
  int grand = ecran.radius() * 9 / 10;
  int rayon = petit + (grand - petit) * taille;
  ecran.clear();
  ecran.circle(ecran.centerX(), ecran.centerY(), rayon, STEAMI_BLUE, true);
  ecran.text(texte);
}

void attendreReprise() {
  dessinerCercle("Pause", 0);
  ecran.subtitle("A : reprendre");
  ecran.show();
  while (!boutons.wasPressed(SteamiButton::A)) {
    delay(50);
  }
}

void suivreEtape(Etape etape) {
  unsigned long debut = millis();
  unsigned long passe = 0;
  while (passe < etape.duree) {
    float part = (float)passe / etape.duree;  // de 0 à 1
    dessinerCercle(etape.nom, etape.depart + (etape.arrivee - etape.depart) * part);
    ecran.show();
    if (boutons.wasPressed(SteamiButton::A)) {
      attendreReprise();
      debut = millis();  // reprendre l'étape au début
    }
    passe = millis() - debut;
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
}

// Un tour de loop() : une respiration complète.
void loop() {
  for (Etape etape : ETAPES) {
    suivreEtape(etape);
  }
  compte++;
  Serial.print("Respirations : ");
  Serial.println(compte);
}
