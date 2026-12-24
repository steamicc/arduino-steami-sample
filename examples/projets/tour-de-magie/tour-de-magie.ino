// Petit projet : un tour de magie.
//
// Montrer le chapeau vide sur l'écran. Un camarade passe la main au-dessus :
// rien. Le magicien passe la sienne, avec un petit aimant caché entre les
// doigts : un visage sort du chapeau !
//
// Le magnétomètre sent l'aimant, que personne ne voit. Le programme mesure
// d'abord le champ sans aimant, puis surveille l'écart : c'est ainsi qu'il ne
// confond pas l'aimant avec le champ de la Terre ou un meuble en fer.
//
// Pour aller plus loin : préparer deux tours, un pour chaque face de l'aimant.
// Le champ change de sens quand on le retourne : comparer magnetometre.z() à sa
// valeur sans aimant, au-dessus pour une face, au-dessous pour l'autre.
//
// Matériel : le magnétomètre, l'écran et le buzzer de la carte, sur toutes les
// révisions. Un petit aimant, à garder loin des cartes bancaires.

#include <SteamiScreen.h>
#include <SteamiMagnetometer.h>

const float SEUIL_UT = 40;  // microteslas

SteamiScreen ecran;
SteamiMagnetometer magnetometre;

float repos = 0;  // champ mesuré sans aimant
bool sorti = false;

void dessinerVisage(int y) {
  int cx = ecran.centerX();
  int r = ecran.radius();
  ecran.circle(cx, y, r / 3, STEAMI_YELLOW, true);
  ecran.circle(cx - r / 9, y - r / 12, r / 24, STEAMI_DARK, true);
  ecran.circle(cx + r / 9, y - r / 12, r / 24, STEAMI_DARK, true);
  ecran.arc(cx, y, r / 5, 120, 120, STEAMI_DARK, 3);
}

// La hauteur du visage au-dessus du chapeau va de 0 (caché) à 10 (sorti).
void dessinerChapeau(int hauteur) {
  int cx = ecran.centerX();
  int r = ecran.radius();
  int bord = ecran.centerY() + r / 8;
  ecran.clear();
  if (hauteur > 0) {
    dessinerVisage(bord - hauteur * r / 22);
  }
  // Le chapeau passe devant le visage : la coiffe, le ruban, puis le bord
  ecran.rect(cx - 4 * r / 10, bord, 8 * r / 10, 5 * r / 10, STEAMI_GRAY, true);
  ecran.rect(cx - 4 * r / 10, bord + r / 12, 8 * r / 10, r / 10, STEAMI_RED, true);
  ecran.rect(cx - 6 * r / 10, bord - r / 20, 12 * r / 10, r / 10, STEAMI_GRAY, true);
  ecran.show();
}

// Moyenne de 20 mesures, en une seconde.
float mesurerRepos() {
  float somme = 0;
  for (int i = 0; i < 20; i++) {
    somme += magnetometre.strength();
    delay(50);
  }
  return somme / 20;
}

void sortirVisage() {
  Serial.println("Abracadabra !");
  for (int hauteur = 1; hauteur <= 10; hauteur++) {
    dessinerChapeau(hauteur);
    tone(SPEAKER, 400 + 80 * hauteur, 40);
  }
  delay(1500);
}

void rentrerVisage() {
  for (int hauteur = 9; hauteur >= 0; hauteur--) {
    dessinerChapeau(hauteur);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  magnetometre.begin();
  repos = mesurerRepos();
  dessinerChapeau(0);
  if (isnan(repos)) {
    Serial.println("Le magnétomètre ne répond pas");
  } else {
    Serial.print("Prêt. Champ au repos : ");
    Serial.print(lrintf(repos));
    Serial.println(" uT");
  }
}

void loop() {
  bool aimant = fabsf(magnetometre.strength() - repos) > SEUIL_UT;
  if (aimant && !sorti) {
    sorti = true;
    sortirVisage();
  } else if (sorti && !aimant) {
    sorti = false;
    rentrerVisage();
  }
  delay(50);
}
