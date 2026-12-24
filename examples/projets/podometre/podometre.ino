// Petit projet : un podomètre.
//
// Compte les pas quand la carte est dans une poche ou tenue à la main. L'arc
// autour de l'écran avance vers l'objectif ; un visage content le fête quand il
// est atteint. MENU remet le compteur à zéro.
//
// Marcher secoue un peu la carte : la force mesurée par l'accéléromètre passe
// au-dessus de 1 g à chaque pas, puis redescend. Un pas compte quand la force
// dépasse SEUIL_HAUT. Le suivant n'est possible qu'une fois la force repassée
// sous SEUIL_BAS, et plus de 300 ms après le précédent : sans ces deux règles,
// une seule secousse compterait plusieurs fois.
//
// Pour aller plus loin : régler les deux seuils sur sa propre marche (compter
// 50 pas et comparer), ou afficher la distance, avec la longueur d'un pas.
//
// Matériel : l'accéléromètre, l'écran et le bouton MENU de la carte, sur toutes
// les révisions. Sur batterie pour marcher avec.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiAccelerometer.h>

const int OBJECTIF = 100;            // pas
const float SEUIL_HAUT = 1.25;       // g
const float SEUIL_BAS = 1.1;         // g
const unsigned long ECART_MS = 300;  // temps minimum entre deux pas

SteamiScreen ecran;
SteamiButtons boutons;
SteamiAccelerometer accelerometre;

int pas = 0;
bool leve = false;      // vrai entre le début d'un pas et le retour au calme
unsigned long dernier;  // l'heure du dernier pas

void afficher() {
  ecran.clear();
  if (pas >= OBJECTIF) {
    ecran.gauge(OBJECTIF, 0, OBJECTIF, STEAMI_GREEN);
    ecran.face(SteamiFace::HAPPY, true);
  } else {
    ecran.gauge(pas, 0, OBJECTIF, STEAMI_YELLOW);
    ecran.value(pas, "pas");
  }
  ecran.show();
}

void compterUnPas() {
  pas++;
  Serial.print("Pas : ");
  Serial.println(pas);
  // Dessiner prend du temps : seulement quand le nombre change
  afficher();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  accelerometre.begin();
  dernier = millis();
  afficher();
}

void loop() {
  float force = accelerometre.strength();
  unsigned long maintenant = millis();
  if (force > SEUIL_HAUT && !leve && maintenant - dernier > ECART_MS) {
    leve = true;
    dernier = maintenant;
    compterUnPas();
  } else if (force < SEUIL_BAS) {
    leve = false;
  }

  if (boutons.wasPressed(SteamiButton::MENU)) {
    pas = 0;
    afficher();
  }
  delay(20);
}
