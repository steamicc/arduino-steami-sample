// Activité « Calibrer la boussole » : portage du programme MicroPython
// activites/calibration-boussole de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/blob/main/examples/activites/calibration-boussole/main.py
//
// Le magnétomètre mesure le champ magnétique de la Terre, mais aussi celui des pièces
// aimantées de la carte elle-même, qui tourne avec elle. Quand la carte tourne à plat, le
// champ terrestre devrait décrire un cercle centré sur zéro (x et y en µT) ; le champ de
// la carte décale ce cercle. Le centre du cercle est donc l'écart à corriger : sur chaque
// axe, il vaut (minimum + maximum) / 2. Valeur corrigée = mesure - centre.
//
// - A : pendant 15 secondes, tourner lentement la carte à plat, sur au moins un tour
//   complet. Le croquis garde le minimum et le maximum de x et de y, puis calcule le
//   centre. Si la carte n'a pas assez tourné (moins de 25 µT entre le minimum et le
//   maximum d'un axe), il le dit.
// - Ensuite, en continu : le cap brut et le cap corrigé (0 quand le haut de l'écran vise
//   le nord magnétique, 90 vers l'est), et l'intensité du champ corrigé, avec son minimum
//   et son maximum depuis la calibration. Si la correction est bonne, cette intensité
//   change peu quand la carte tourne à plat, et le cap corrigé suit les directions connues.
//
// Pour le lycée, le moniteur série donne aussi le demi-axe (maximum - minimum) / 2 de
// chaque axe, z compris si la carte a aussi été basculée : des demi-axes différents
// montrent un cercle écrasé en ellipse, que corrige un facteur d'échelle par axe, comme
// le fait SteamiCompass::calibrate().
//
// Le croquis lit le magnétomètre par son pilote, sans la calibration que la carte a
// peut-être enregistrée (clé cm de la zone de configuration) : il dit au démarrage si
// elle existe, et mesure quand même le capteur seul. Il ne modifie rien sur la carte.
// Pour enregistrer une calibration, l'exemple CompassCalibration (steami_board) de la
// bibliothèque STeaMi le fait, avec calibrate(12, true). Moniteur série à 115200 bauds.

#include <SteamiBoard.h>
#include <SteamiButtons.h>
#include <SteamiConfig.h>
#include <SteamiLIS2MDL.h>
#include <SteamiScreen.h>
#include <math.h>

const uint32_t DUREE_MS = 15000;   // durée de l'enregistrement
const float ETENDUE_MIN_UT = 25.0f;  // écart minimal entre le minimum et le maximum de x et y

SteamiScreen ecran;
SteamiButtons boutons;
SteamiLIS2MDL* magneto = nullptr;  // le pilote partagé, sans la calibration enregistrée

bool centreConnu = false;
float cx = 0, cy = 0;
float intensiteMin = NAN, intensiteMax = NAN;

// --- Affichage de lignes centrées (show_lines du programme MicroPython) ----

// Vrai si le texte, centré, haut de h pixels à partir de la ligne y, tient dans le
// cercle de l'écran.
bool dansLeCercle(const String& texte, int y, int h) {
  long cy = ecran.centerY();
  long dy = max(labs(y - cy), labs(y + h - 1 - cy));
  long w = ecran.textWidth(texte.c_str());
  long r = ecran.radius();
  return w * w + 4 * dy * dy <= 4 * r * r;
}

// Dessine n lignes centrées, empilées au milieu de l'écran. ecart : espace entre deux
// lignes, en huitièmes de la hauteur du texte ; sur l'écran rond, il diminue jusqu'à 0
// pour que toutes les lignes tiennent dans le cercle.
void afficherLignes(const String lignes[], int n, int ecart = 2) {
  int h = ecran.textHeight();
  int pas = h;
  int haut = 0;
  for (int g = ecart; g >= 0; g--) {
    pas = h + h * g / 8;
    haut = (ecran.height() - (n - 1) * pas - h) / 2;
    bool tout = true;
    for (int i = 0; i < n && tout; i++) {
      tout = dansLeCercle(lignes[i], haut + i * pas, h);
    }
    if (tout) {
      break;
    }
  }
  for (int i = 0; i < n; i++) {
    const char* t = lignes[i].c_str();
    ecran.text(t, (ecran.width() - ecran.textWidth(t)) / 2, haut + i * pas);
  }
}

// Efface l'écran, dessine les lignes et l'affiche.
void afficher(const String lignes[], int n) {
  ecran.clear();
  afficherLignes(lignes, n);
  ecran.show();
}

// Texte de v avec `decimales` décimales, précédé de son signe si `avecSigne`. Une valeur
// qui s'arrondit à zéro s'écrit « 0.000 » ou « +0.000 », jamais « -0.000 ».
String nombre(float v, int decimales, bool avecSigne = false) {
  String texte = String(v, decimales);
  if (texte.startsWith("-") && texte.toFloat() == 0) {
    texte.remove(0, 1);
  }
  return (avecSigne && !isnan(v) && !texte.startsWith("-") ? "+" : "") + texte;
}

// Milieu de [minimum, maximum] dans milieu ; faux si l'étendue est inférieure à etendueMin.
bool centre(float minimum, float maximum, float etendueMin, float& milieu) {
  if (maximum - minimum < etendueMin) {
    return false;
  }
  milieu = (minimum + maximum) / 2;
  return true;
}

// --- Mesures ------------------------------------------------------------------

// Cap en degrés, de 0 à 360, à plat : même formule que le pilote LIS2MDL (atan2(-x, y)).
float cap(float x, float y) {
  float a = fmodf(atan2f(-x, y) * 180.0f / PI, 360.0f);
  return a < 0 ? a + 360.0f : a;
}

// Minimums et maximums de x, y, z pendant DUREE_MS ; faux si le capteur ne répond plus.
bool enregistrer(float minimum[3], float maximum[3]) {
  for (int axe = 0; axe < 3; axe++) {
    minimum[axe] = INFINITY;
    maximum[axe] = -INFINITY;
  }
  uint32_t debut = millis();
  while (millis() - debut < DUREE_MS) {
    MagneticFieldUt champ = magneto->magneticFieldUt();
    if (isnan(champ.x)) {
      return false;
    }
    float v[3] = {champ.x, champ.y, champ.z};
    for (int axe = 0; axe < 3; axe++) {
      minimum[axe] = min(minimum[axe], v[axe]);
      maximum[axe] = max(maximum[axe], v[axe]);
    }
    // En entier signé : la dernière lecture peut finir après DUREE_MS (0 s, comme en
    // MicroPython).
    int32_t restantMs = (int32_t)DUREE_MS - (int32_t)(millis() - debut);
    int32_t reste = restantMs < 0 ? 0 : restantMs / 1000 + 1;
    String l[] = {"Tourner", "la carte", String(reste) + " s"};
    afficher(l, 3);
    delay(50);
  }
  return true;
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();

  magneto = Steami.lis2mdl();
  if (magneto == nullptr) {
    Serial.println("Pas de magnétomètre : le LIS2MDL ne répond pas.");
    String l[] = {"Pas de", "magnetometre"};
    afficher(l, 2);
    while (true) {
      delay(1000);
    }
  }

  SteamiConfig* config = Steami.config();
  MagnetometerCalibration enregistree;
  if (config != nullptr && config->getMagnetometerCalibration(enregistree)) {
    Serial.println("Une calibration de la boussole est enregistrée sur la carte.");
    Serial.println("Ce programme ne l'applique pas : il mesure le capteur seul.");
    String cal[] = {"Calibration", "enregistree", "non appliquee"};
    afficher(cal, 3);
    delay(2000);
  } else {
    Serial.println("Aucune calibration de la boussole n'est enregistrée sur la carte.");
  }

  String l[] = {"Boussole", "A : calibrer"};
  afficher(l, 2);
  Serial.println("Appuyer sur A, puis tourner lentement la carte à plat pendant 15 s.");
}

void loop() {
  if (boutons.wasPressed(SteamiButton::A)) {
    float minimum[3], maximum[3];
    if (!enregistrer(minimum, maximum)) {
      Serial.println("Le magnétomètre ne répond plus.");
      String l[] = {"Mesure", "impossible"};
      afficher(l, 2);
      delay(2000);
      return;
    }
    const char noms[] = "xyz";
    for (int axe = 0; axe < 3; axe++) {
      Serial.print(noms[axe]);
      Serial.print(" : min ");
      Serial.print(minimum[axe], 1);
      Serial.print(" max ");
      Serial.print(maximum[axe], 1);
      Serial.print(" µT, demi-axe ");
      Serial.print((maximum[axe] - minimum[axe]) / 2, 1);
      Serial.println(" µT");
    }
    float x, y;
    if (!centre(minimum[0], maximum[0], ETENDUE_MIN_UT, x) ||
        !centre(minimum[1], maximum[1], ETENDUE_MIN_UT, y)) {
      // L'ancienne correction est abandonnée : le message reste à l'écran jusqu'à A.
      centreConnu = false;
      Serial.println("Pas assez tourné : faire au moins un tour complet, à plat, puis A.");
      String l[] = {"Tourner", "davantage", "A : recommencer"};
      afficher(l, 3);
      return;
    }
    cx = x;
    cy = y;
    centreConnu = true;
    intensiteMin = intensiteMax = NAN;
    Serial.print("Centre (écart à corriger) : x=");
    Serial.print(cx, 1);
    Serial.print(" y=");
    Serial.print(cy, 1);
    Serial.println(" µT");
    String l[] = {"Centre (uT)", "x " + nombre(cx, 1), "y " + nombre(cy, 1)};
    afficher(l, 3);
    delay(3000);
  }

  if (centreConnu) {
    MagneticFieldUt champ = magneto->magneticFieldUt();
    if (!isnan(champ.x)) {
      float x = champ.x - cx;
      float y = champ.y - cy;
      float intensite = sqrtf(x * x + y * y);
      if (isnan(intensiteMin)) {
        intensiteMin = intensiteMax = intensite;
      }
      intensiteMin = min(intensiteMin, intensite);
      intensiteMax = max(intensiteMax, intensite);
      String l[] = {"Brut " + String(lroundf(cap(champ.x, champ.y)) % 360),
                    "Corrige " + String(lroundf(cap(x, y)) % 360), String(intensite, 1) + " uT",
                    String(lroundf(intensiteMin)) + " a " + String(lroundf(intensiteMax))};
      afficher(l, 4);
    }
  }
  delay(200);
}
