// Niveau à bulle Jacdac : une bulle bouge sur l'écran comme dans un niveau de
// maçon, elle va vers le côté le plus haut. Poser le module sur une table, un
// livre ou un cadre, au bout de son câble : la bulle devient verte quand la
// surface est horizontale, à 2 degrés près. L'écran affiche aussi l'inclinaison.
//
// Matériel : le module Accelerometer du kit Jacdac B de KittenBot, branché sur
// le connecteur Jacdac de la carte, et l'écran. Tenir le module dans le même
// sens que l'écran, texte lisible. Sans le module, la bulle disparaît et
// l'écran le dit.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacAccelerometer capteur;

const float BORD = 0.5;      // force, en g, qui envoie la bulle au bord : une pente de 30 degrés
const float HORIZONTAL = 2;  // degrés

// L'angle entre le module et l'horizontale, en degrés
float inclinaison(JacdacForces f) {
  return degrees(atan2f(sqrtf(f.x * f.x + f.y * f.y), fabsf(f.z)));
}

void dessinerBulle(JacdacForces f, int grand, int bulle, SteamiRgb couleur) {
  // Vers le côté le plus haut
  float dx = -f.x / BORD;
  float dy = -f.y / BORD;
  float trop = max(1.0f, sqrtf(dx * dx + dy * dy));  // la bulle reste dans le cadran
  int course = grand - bulle;
  int x = ecran.centerX() + lrintf(dx / trop * course);
  int y = ecran.centerY() + lrintf(dy / trop * course);
  ecran.circle(x, y, bulle, couleur, true);
}

void setup() {
  Serial.begin(115200);  // un module absent y est signalé (J01)
  ecran.begin();
}

void loop() {
  int grand = ecran.u(34);  // rayon du cadran
  int bulle = ecran.u(6);
  JacdacForces f = capteur.read();
  ecran.clear();
  ecran.title("NIVEAU");
  ecran.circle(ecran.centerX(), ecran.centerY(), grand, STEAMI_GRAY);
  ecran.circle(ecran.centerX(), ecran.centerY(), bulle + ecran.u(3), STEAMI_GRAY);
  if (isnan(f.x)) {  // le module est débranché
    ecran.subtitle("Module absent", STEAMI_LIGHT);
  } else {
    float angle = inclinaison(f);
    dessinerBulle(f, grand, bulle, angle <= HORIZONTAL ? STEAMI_GREEN : STEAMI_YELLOW);
    char texte[12];
    snprintf(texte, sizeof(texte), "%d°", (int)lrintf(angle));
    ecran.subtitle(texte, STEAMI_LIGHT);
  }
  ecran.show();
  delay(50);
}
