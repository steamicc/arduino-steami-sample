// Activité « Calibrer l'accéléromètre » : portage du programme MicroPython
// activites/calibration-accelerometre de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/blob/main/examples/activites/calibration-accelerometre/main.py
//
// Posée à plat, écran vers le haut, la carte devrait mesurer (0, 0, -1) g : la pesanteur
// tire vers le bas, à travers l'écran. Le croquis mesure la moyenne de 50 lectures sur
// chaque axe, affiche l'écart à cette référence (écart = mesure - référence), puis la
// valeur corrigée en continu (valeur corrigée = mesure - écart). Une autre position de la
// carte (posée sur un bord, par exemple) sert à vérifier la correction : un axe doit alors
// donner +1 ou -1 g, les deux autres 0.
//
// - A : mesurer, carte à plat, écran vers le haut (à refaire à volonté).
// - B : pour le lycée, après A, mesurer la carte retournée, écran vers le bas (référence +1 g
//   sur z). Avec les deux mesures de z, le croquis calcule un gain et un décalage :
//   valeur corrigée = mesure x gain + décalage.
//
// Le croquis lit l'accéléromètre par son pilote, sans la calibration que la carte a
// peut-être enregistrée (clé ca de la zone de configuration) : il dit au démarrage si
// elle existe, et mesure quand même l'écart du capteur seul. Il ne modifie rien sur la
// carte. Pour enregistrer une calibration, l'exemple calibrate_accelerometer de la
// bibliothèque STeaMi le fait. Moniteur série à 115200 bauds.

#include <SteamiBoard.h>
#include <SteamiButtons.h>
#include <SteamiConfig.h>
#include <SteamiISM330DL.h>
#include <SteamiScreen.h>
#include <math.h>

const int NB_MESURES = 50;          // lectures moyennées pour une mesure
const uint32_t PAUSE_MS = 20;       // entre deux lectures
const float REFERENCE[3] = {0.0f, 0.0f, -1.0f};  // g, carte à plat, écran vers le haut
const float REFERENCE_Z_BAS = 1.0f;  // g sur z, carte retournée, écran vers le bas
const float ECART_MIN_Z = 1.0f;     // g : les deux mesures de z doivent être assez éloignées

SteamiScreen ecran;
SteamiButtons boutons;
SteamiISM330DL* imu = nullptr;  // le pilote partagé, sans la calibration enregistrée

float ecart[3];
bool ecartConnu = false;
float zHaut = NAN;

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

// --- Calculs (module calibration.py du programme MicroPython) ---------------

// Moyenne des valeurs qui ne sont pas NAN ; NAN s'il n'y en a aucune.
float moyenne(const float valeurs[], int n) {
  float somme = 0;
  int compte = 0;
  for (int i = 0; i < n; i++) {
    if (!isnan(valeurs[i])) {
      somme += valeurs[i];
      compte++;
    }
  }
  return compte > 0 ? somme / compte : NAN;
}

// Gain et décalage tels que mesure x gain + décalage = référence, aux deux points. Faux
// quand une valeur est NAN ou quand les deux mesures sont à moins de ecartMin l'une de
// l'autre (le gain serait absurde).
bool deuxPoints(float m1, float r1, float m2, float r2, float ecartMin, float& gain,
                float& decalage) {
  if (isnan(m1) || isnan(r1) || isnan(m2) || isnan(r2) || fabsf(m2 - m1) < ecartMin) {
    return false;
  }
  gain = (r2 - r1) / (m2 - m1);
  decalage = r1 - gain * m1;
  return true;
}

// --- Mesures ------------------------------------------------------------------

// Une lecture en g ; trois NAN si elle échoue.
SteamiISM330DL::Vector3 lire() {
  SteamiISM330DL::Vector3 v;
  if (!imu->accelerationG(v)) {
    v.x = v.y = v.z = NAN;
  }
  return v;
}

// Moyenne de NB_MESURES lectures sur chaque axe.
void mesurer(float resultat[3]) {
  static float x[NB_MESURES], y[NB_MESURES], z[NB_MESURES];
  for (int i = 0; i < NB_MESURES; i++) {
    SteamiISM330DL::Vector3 v = lire();
    x[i] = v.x;
    y[i] = v.y;
    z[i] = v.z;
    delay(PAUSE_MS);
  }
  resultat[0] = moyenne(x, NB_MESURES);
  resultat[1] = moyenne(y, NB_MESURES);
  resultat[2] = moyenne(z, NB_MESURES);
}

void imprimer(const char* titre, const float v[3]) {
  Serial.print(titre);
  Serial.print(" : x=");
  Serial.print(v[0], 3);
  Serial.print(" y=");
  Serial.print(v[1], 3);
  Serial.print(" z=");
  Serial.println(v[2], 3);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();

  imu = Steami.ism330dl();
  if (imu == nullptr) {
    Serial.println("Pas d'accéléromètre : l'ISM330DL ne répond pas.");
    String l[] = {"Pas", "d'accelerometre"};
    afficher(l, 2);
    while (true) {
      delay(1000);
    }
  }

  SteamiConfig* config = Steami.config();
  AccelerometerCalibration enregistree;
  if (config != nullptr && config->getAccelerometerCalibration(enregistree)) {
    Serial.print("Calibration enregistrée sur la carte : ox=");
    Serial.print(enregistree.offsetX, 3);
    Serial.print(" oy=");
    Serial.print(enregistree.offsetY, 3);
    Serial.print(" oz=");
    Serial.print(enregistree.offsetZ, 3);
    Serial.println(" g.");
    Serial.println("Ce programme ne l'applique pas : il mesure le capteur seul.");
    String cal[] = {"Calibration", "enregistree", "non appliquee"};
    afficher(cal, 3);
    delay(2000);
  } else {
    Serial.println("Aucune calibration de l'accéléromètre n'est enregistrée sur la carte.");
  }

  String l[] = {"A plat", "ecran en haut", "A : mesurer"};
  afficher(l, 3);
  Serial.println("Poser la carte à plat, écran vers le haut, puis appuyer sur A.");
}

// Bouton B, pour le lycée : mesure de z écran vers le bas, puis gain et décalage de z.
void mesurerEcranEnBas() {
  String attente[] = {"Ecran en bas", "Mesure...", "ne pas bouger"};
  afficher(attente, 3);
  delay(2000);  // le temps de retourner la carte
  float m[3];
  mesurer(m);
  float zBas = m[2];
  if (!isnan(zBas)) {
    Serial.print("Écran en bas : z=");
    Serial.print(zBas, 3);
    Serial.print(" g (référence ");
    Serial.print(REFERENCE_Z_BAS, 1);
    Serial.println(" g).");
  }
  float gain, decalage;
  if (isnan(zBas)) {
    Serial.println("Mesure impossible : l'accéléromètre ne répond plus.");
    String l[] = {"Mesure", "impossible"};
    afficher(l, 2);
  } else if (!deuxPoints(zHaut, REFERENCE[2], zBas, REFERENCE_Z_BAS, ECART_MIN_Z, gain,
                         decalage)) {
    Serial.println("Mesures trop proches : la carte était-elle bien retournée ?");
    String l[] = {"Mesures", "trop proches"};
    afficher(l, 2);
  } else {
    Serial.print("Axe z : gain=");
    Serial.print(gain, 4);
    Serial.print(" décalage=");
    Serial.print(decalage, 4);
    Serial.println(" g.");
    String l[] = {"Axe z", "gain " + String(gain, 4), "dec. " + nombre(decalage, 4)};
    afficher(l, 3);
  }
  delay(4000);
}

void loop() {
  if (boutons.wasPressed(SteamiButton::A)) {
    String attente[] = {"Mesure...", "ne pas bouger"};
    afficher(attente, 2);
    float m[3];
    mesurer(m);
    if (isnan(m[0]) || isnan(m[1]) || isnan(m[2])) {
      Serial.println("Mesure impossible : l'accéléromètre ne répond plus.");
      String l[] = {"Mesure", "impossible"};
      afficher(l, 2);
      delay(2000);
      return;
    }
    for (int axe = 0; axe < 3; axe++) {
      ecart[axe] = m[axe] - REFERENCE[axe];
    }
    ecartConnu = true;
    zHaut = m[2];
    imprimer("Mesure (g)   ", m);
    imprimer("Référence (g)", REFERENCE);
    imprimer("Écart (g)    ", ecart);
    String l[] = {"Ecart (g)", "x " + nombre(ecart[0], 3), "y " + nombre(ecart[1], 3),
                  "z " + nombre(ecart[2], 3)};
    afficher(l, 4);
    delay(3000);
  }

  if (boutons.wasPressed(SteamiButton::B)) {
    if (isnan(zHaut)) {
      Serial.println("Mesurer d'abord la carte écran en haut (A).");
      String l[] = {"Mesurer", "d'abord", "avec A"};
      afficher(l, 3);
      delay(3000);
    } else {
      mesurerEcranEnBas();
    }
  }

  if (ecartConnu) {
    SteamiISM330DL::Vector3 v = lire();
    float c[3] = {v.x - ecart[0], v.y - ecart[1], v.z - ecart[2]};
    if (!isnan(c[0]) && !isnan(c[1]) && !isnan(c[2])) {
      String l[] = {"Corrige (g)", "x " + nombre(c[0], 3), "y " + nombre(c[1], 3),
                    "z " + nombre(c[2], 3), "A : refaire"};
      afficher(l, 5);
    }
  }
  delay(200);
}
