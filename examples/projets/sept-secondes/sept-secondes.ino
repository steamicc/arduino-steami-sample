// Petit projet : sept secondes, pile.
//
// Appuyer sur A, compter sept secondes dans sa tête, puis appuyer de nouveau.
// L'écran montre le temps réel, et le record : le plus petit écart avec sept
// secondes. Le moniteur série donne l'écart de chaque essai. Pendant l'attente,
// rien ne donne l'heure.
//
// millis() compte les millisecondes depuis le démarrage. La différence entre
// deux lectures donne une durée.
//
// Pour aller plus loin : jouer sur dix essais et calculer l'écart moyen, ou
// changer CIBLE_MS.
//
// Matériel : le bouton A et l'écran de la carte, sur toutes les révisions.

#include <SteamiScreen.h>
#include <SteamiButtons.h>

SteamiScreen ecran;
SteamiButtons boutons;

const long CIBLE_MS = 7000;

long record = -1;  // le plus petit écart, en ms ; -1 avant le premier essai

void attendreA() {
  while (!boutons.wasPressed(SteamiButton::A)) {
    delay(5);
  }
}

// Écrire dans texte une durée en secondes : 6540 ms donnent "6.54".
void enSecondes(char* texte, size_t taille, long ms) {
  long centiemes = (ms + 5) / 10;  // au plus proche
  snprintf(texte, taille, "%ld.%02ld", centiemes / 100, centiemes % 100);
}

void dessinerAttente() {
  ecran.clear();
  ecran.text("Compte...", SteamiAt::CENTER, STEAMI_YELLOW);
  ecran.subtitle("A : stop");
  ecran.show();
}

const char* commenter(long duree, long ecart) {
  if (ecart < 5) {  // l'écart s'affiche 0.00
    return "Pile !";
  }
  if (duree < CIBLE_MS) {
    return "Trop court";
  }
  return "Trop long";
}

void montrerResultat(long duree, long ecart) {
  char temps[16];
  char difference[16];
  char meilleur[16];
  enSecondes(temps, sizeof(temps), duree);
  enSecondes(difference, sizeof(difference), ecart);
  enSecondes(meilleur, sizeof(meilleur), record);
  Serial.printf("Temps : %s s, écart : %s s\n", temps, difference);

  char grand[20];
  char ligne[28];
  snprintf(grand, sizeof(grand), "%s s", temps);
  snprintf(ligne, sizeof(ligne), "Record %s s", meilleur);
  ecran.clear();
  ecran.title(commenter(duree, ecart));
  ecran.text(grand, SteamiAt::CENTER, ecart < 300 ? STEAMI_GREEN : STEAMI_RED, 2);
  ecran.subtitle(ligne, "A : rejouer");
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  ecran.clear();
  ecran.title("7 secondes");
  ecran.text("A : partir");
  ecran.show();
}

void loop() {
  attendreA();
  unsigned long debut = millis();
  dessinerAttente();

  attendreA();
  long duree = millis() - debut;
  long ecart = abs(duree - CIBLE_MS);
  if (record < 0 || ecart < record) {
    record = ecart;
  }
  montrerResultat(duree, ecart);
}
