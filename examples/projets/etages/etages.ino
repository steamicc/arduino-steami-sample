// Petit projet : compter les étages montés.
//
// Compte les étages montés à pied, grâce à la pression de l'air : elle baisse
// d'environ 0,36 hPa quand on monte de trois mètres. MENU remet à zéro.
//
// - La mesure tremble un peu : chaque nouvelle valeur ne compte que pour un
//   dixième, ce qui la lisse.
// - Un étage compte quand on est monté de ETAGE_M mètres depuis le point le
//   plus bas. Descendre ne retire rien : le point de départ descend avec soi.
// - La météo change aussi la pression, mais bien plus lentement que des jambes.
//
// Pour aller plus loin : mesurer la hauteur d'un vrai étage et changer ETAGE_M,
// ou compter aussi les étages descendus.
//
// Matériel : le capteur de pression, l'écran et le bouton MENU de la carte, sur
// toutes les révisions. Sur batterie pour monter avec.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiPressure.h>

const float ETAGE_M = 2.8;
const int OBJECTIF = 10;           // étages
const float METRES_PAR_HPA = 8.4;  // près du niveau de la mer

SteamiScreen ecran;
SteamiButtons boutons;
SteamiPressure barometre;

float pression;  // lissée, en hPa
float pointBas;  // la pression la plus forte : le point le plus bas
int etages = 0;

void afficher(float metres) {
  char hauteur[20];
  if (isnan(metres)) {  // le capteur n'a encore rien mesuré
    snprintf(hauteur, sizeof(hauteur), "Pas de mesure");
  } else {
    int dixiemes = lrintf(metres * 10);
    snprintf(hauteur, sizeof(hauteur), "+%d.%d m", dixiemes / 10, dixiemes % 10);
  }
  SteamiRgb couleur = etages >= OBJECTIF ? STEAMI_GREEN : STEAMI_YELLOW;
  ecran.clear();
  ecran.gauge(min(etages, OBJECTIF), 0, OBJECTIF, couleur);
  ecran.value(etages, "étages");
  ecran.subtitle(hauteur);
  ecran.show();
}

// Lit le capteur et rend la hauteur, en mètres, au-dessus du point le plus bas.
float mesurerHauteur() {
  float mesure = barometre.read();
  if (isnan(pression)) {  // pas de mesure au départ : commencer par celle-ci
    pression = mesure;
    pointBas = mesure;
  } else if (!isnan(mesure)) {  // NAN quand le capteur ne répond pas
    // Lisser : neuf dixièmes de l'ancienne valeur, un dixième de la nouvelle
    pression = 0.9 * pression + 0.1 * mesure;
  }
  if (pression > pointBas) {
    pointBas = pression;
  }
  return (pointBas - pression) * METRES_PAR_HPA;
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  barometre.begin();
  pression = barometre.read();
  pointBas = pression;
}

void loop() {
  float metres = mesurerHauteur();
  if (metres >= ETAGE_M) {
    etages++;
    pointBas -= ETAGE_M / METRES_PAR_HPA;  // l'étage suivant part d'ici
    metres -= ETAGE_M;
    Serial.print("Étages : ");
    Serial.println(etages);
  }
  if (boutons.wasPressed(SteamiButton::MENU)) {
    etages = 0;
    pointBas = pression;
    metres = 0;
  }
  afficher(metres);
  delay(100);
}
