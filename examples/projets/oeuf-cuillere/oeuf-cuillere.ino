// Petit projet : la course à l'œuf.
//
// Tenir la carte à plat comme une cuillère, et marcher sans faire tomber l'œuf.
// Il roule du côté où la carte penche, et prend de la vitesse. L'écran compte
// les secondes tenues ; A recommence.
//
// À chaque image, l'inclinaison change la vitesse, et la vitesse change la
// position : c'est ainsi que l'on simule un objet qui roule. Le frottement
// (FREIN) retire un peu de vitesse à chaque fois.
//
// Pour aller plus loin : rendre l'œuf plus vif toutes les dix secondes, ou
// courir en équipe.
//
// Matériel : l'accéléromètre, l'écran, le buzzer et le bouton A de la carte,
// sur toutes les révisions.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiAccelerometer.h>

SteamiScreen ecran;
SteamiButtons boutons;
SteamiAccelerometer accelerometre;

const float ELAN = 0.03;  // part du rayon gagnée en vitesse, par image, pour 1 g
const float FREIN = 0.97;

int record = 0;  // en secondes

void dessiner(int xOeuf, int yOeuf, int bord, int secondes) {
  int r = ecran.radius();
  char texte[16];
  snprintf(texte, sizeof(texte), "%d s", secondes);
  ecran.clear();
  ecran.circle(ecran.centerX(), ecran.centerY(), bord, STEAMI_GRAY);
  ecran.circle(xOeuf, yOeuf, r / 8, STEAMI_WHITE, true);
  ecran.circle(xOeuf, yOeuf, r / 16, STEAMI_YELLOW, true);
  ecran.subtitle(texte);
  ecran.show();
}

// Une partie ; renvoie le temps tenu, en secondes.
int jouer() {
  int r = ecran.radius();
  float bord = 0.85f * r;
  float x = 0, y = 0;    // la position de l'œuf, depuis le centre de l'écran
  float vx = 0, vy = 0;  // sa vitesse, en pixels par image
  unsigned long debut = millis();
  while (x * x + y * y < bord * bord) {
    SteamiVector a = accelerometre.read();
    if (isnan(a.x)) {
      break;  // le capteur ne répond pas : la partie s'arrête
    }
    // Pencher à droite donne a.y > 0, vers le haut de l'écran donne a.x > 0
    vx = (vx + a.y * ELAN * r) * FREIN;
    vy = (vy - a.x * ELAN * r) * FREIN;
    x += vx;
    y += vy;
    dessiner(ecran.centerX() + x, ecran.centerY() + y, bord, (millis() - debut) / 1000);
    delay(20);
  }
  return (millis() - debut) / 1000;
}

void dessinerAccueil() {
  char texte[24];
  snprintf(texte, sizeof(texte), "Record %d s", record);
  ecran.clear();
  ecran.title("Oeuf");
  ecran.text("A : partir");
  ecran.subtitle(texte);
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  accelerometre.begin();
}

void loop() {
  dessinerAccueil();
  while (!boutons.wasPressed(SteamiButton::A)) {
    delay(20);
  }

  int temps = jouer();
  record = max(record, temps);
  Serial.print("Tenu ");
  Serial.print(temps);
  Serial.print(" s, record ");
  Serial.print(record);
  Serial.println(" s");
  tone(SPEAKER, 150, 400);
  ecran.clear();
  ecran.title("Splash !", STEAMI_RED);
  ecran.value(temps, "s");
  ecran.show();
  delay(2000);
  boutons.wasPressed(SteamiButton::A);  // oublier un appui fait pendant la partie
}
