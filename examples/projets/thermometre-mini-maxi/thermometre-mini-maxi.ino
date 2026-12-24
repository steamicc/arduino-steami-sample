// Petit projet : un thermomètre mini-maxi.
//
// Garde la température la plus basse et la plus haute depuis le départ, comme
// les thermomètres de jardin. Sur le cadran, l'aiguille blanche suit la mesure,
// la bleue marque le minimum, la rouge le maximum. A les ramène à la mesure du
// moment.
//
// Le moniteur série reçoit une ligne par mesure, avec un nom devant chaque
// nombre.
//
// Pour aller plus loin : enregistrer le minimum et le maximum de chaque jour
// dans le fichier du disque USB, avec SteamiUsbFile.
//
// Matériel : le capteur de température, l'écran et le bouton A de la carte, sur
// toutes les révisions.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiTemperature.h>

const int BAS = -10;  // °C, à gauche du cadran
const int HAUT = 50;  // °C, à droite

SteamiScreen ecran;
SteamiButtons boutons;
SteamiTemperature thermometre;

float mini;
float maxi;

// L'angle d'une température sur le cadran, en radians.
float angleDe(float temperature) {
  float part = (constrain(temperature, BAS, HAUT) - BAS) / (HAUT - BAS);
  return radians(150 + 240 * part);
}

void dessinerAiguille(float temperature, float longueur, SteamiRgb couleur) {
  int cx = ecran.centerX();
  int cy = ecran.centerY();
  int r = ecran.radius();
  float c = cosf(angleDe(temperature));
  float s = sinf(angleDe(temperature));
  int largeur = r / 20;
  ecran.triangle(cx - s * largeur, cy + c * largeur,
                 cx + s * largeur, cy - c * largeur,
                 cx + c * longueur * r, cy + s * longueur * r,
                 couleur, true);
}

void dessinerGraduations() {
  int cx = ecran.centerX();
  int cy = ecran.centerY();
  int r = ecran.radius();
  for (int degres = BAS; degres <= HAUT; degres += 10) {
    float c = cosf(angleDe(degres));
    float s = sinf(angleDe(degres));
    ecran.line(cx + 0.88f * r * c, cy + 0.88f * r * s,
               cx + 0.97f * r * c, cy + 0.97f * r * s, STEAMI_GRAY);
    char texte[8];
    snprintf(texte, sizeof(texte), "%d", degres);
    int x = (int)(cx + 0.74f * r * c) - ecran.textWidth(texte) / 2;
    int y = (int)(cy + 0.74f * r * s) - ecran.textHeight() / 2;
    ecran.text(texte, x, y, STEAMI_GRAY);
  }
}

void afficher(float temperature) {
  // La température en dixièmes de degré : 215 s'écrit 21.5
  int dixiemes = lrintf(temperature * 10);
  const char* signe = dixiemes < 0 ? "-" : "";
  char mesure[16];
  char bornes[28];
  snprintf(mesure, sizeof(mesure), "%s%d.%d C", signe, abs(dixiemes) / 10, abs(dixiemes) % 10);
  snprintf(bornes, sizeof(bornes), "%d / %d", (int)lrintf(mini), (int)lrintf(maxi));

  ecran.clear();
  dessinerGraduations();
  dessinerAiguille(mini, 0.55, STEAMI_BLUE);
  dessinerAiguille(maxi, 0.55, STEAMI_RED);
  dessinerAiguille(temperature, 0.6, STEAMI_WHITE);
  ecran.circle(ecran.centerX(), ecran.centerY(), ecran.radius() / 14, STEAMI_WHITE, true);
  ecran.subtitle(mesure, bornes);
  ecran.show();
}

void afficherPanne() {
  Serial.println("Le capteur ne répond pas");
  ecran.clear();
  ecran.text("Pas de mesure");
  ecran.show();
}

void ecrireLigne(float temperature) {
  Serial.print("temp: ");
  Serial.print(temperature, 1);
  Serial.print(" mini: ");
  Serial.print(mini, 1);
  Serial.print(" maxi: ");
  Serial.println(maxi, 1);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  thermometre.begin();
  mini = thermometre.read();
  maxi = mini;
}

void loop() {
  float temperature = thermometre.read();
  if (isnan(temperature)) {
    afficherPanne();
    delay(500);
    return;
  }
  // Sans mesure au départ, le minimum et le maximum commencent ici
  if (boutons.wasPressed(SteamiButton::A) || isnan(mini)) {
    mini = temperature;
    maxi = temperature;
  }
  mini = min(mini, temperature);
  maxi = max(maxi, temperature);
  ecrireLigne(temperature);
  afficher(temperature);
  delay(500);
}
