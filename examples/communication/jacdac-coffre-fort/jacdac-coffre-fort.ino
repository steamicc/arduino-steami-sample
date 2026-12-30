// Coffre-fort Jacdac : le coffre a un code secret de trois chiffres, tiré au
// hasard. Le bouton rotatif sert de molette : tourner fait défiler les chiffres
// de 0 à 9 sur l'écran, et le buzzer fait un petit clic quand la molette passe
// sur le bon chiffre. Appuyer sur la molette valide le chiffre ; une erreur
// remet le code à zéro. Une fois les trois chiffres trouvés, approcher l'aimant
// (la clé) du capteur d'aimant ouvre le coffre : animation verte et mélodie. Un
// appui sur la molette relance une partie.
//
// Matériel : les modules Rotary Button, Magnet Sensor et RGB Ring du kit Jacdac
// A de KittenBot, branchés sur le connecteur Jacdac de la carte, et un aimant.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacRotaryButton molette;
JacdacMagnetSensor aimant;
JacdacRgbRing anneau;

const int NB_LED = 8;  // LED de l'anneau du kit A
const int NB_CHIFFRES = 3;
const int MELODIE[4] = {523, 659, 784, 1047};  // do, mi, sol, do
const int AUCUN = -1;  // aucun chiffre affiché : dessiner l'écran

int code[NB_CHIFFRES];     // le code secret
bool codeTire = false;     // le code est tiré au premier geste du joueur
int trouves[NB_CHIFFRES];  // les chiffres déjà trouvés
int nbTrouves = 0;

// Le reste d'une division, toujours positif : la position de la molette peut
// être négative.
int reste(int nombre, int diviseur) {
  return (nombre % diviseur + diviseur) % diviseur;
}

void demander(const char* nom) {
  ecran.clear();
  ecran.title("COFFRE-FORT");
  ecran.subtitle("Brancher :", nom, STEAMI_WHITE);
  ecran.show();
}

// Attend la molette si elle est débranchée ; rend true s'il a fallu attendre.
bool attendreMolette() {
  if (molette.isConnected()) {
    return false;
  }
  demander("Bouton rotatif");
  while (!molette.isConnected()) {
    delay(200);
  }
  return true;
}

// La même chose pour le capteur d'aimant
bool attendreAimant() {
  if (aimant.isConnected()) {
    return false;
  }
  demander("Capteur d'aimant");
  while (!aimant.isConnected()) {
    delay(200);
  }
  return true;
}

// La même chose pour l'anneau
bool attendreAnneau() {
  if (anneau.isConnected()) {
    return false;
  }
  demander("Anneau de LED");
  while (!anneau.isConnected()) {
    delay(200);
  }
  return true;
}

void afficher(int chiffre, const char* message) {
  char etiquette[24] = "Code trouvé";
  if (nbTrouves < NB_CHIFFRES) {
    snprintf(etiquette, sizeof(etiquette), "Chiffre %d", nbTrouves + 1);
  }
  char texte[] = "Code : _ _ _";
  for (int i = 0; i < nbTrouves; i++) {
    texte[7 + 2 * i] = '0' + trouves[i];  // le chiffre remplace son tiret
  }
  ecran.clear();
  ecran.title("COFFRE-FORT");
  ecran.value(chiffre, nullptr, SteamiAt::CENTER, etiquette, STEAMI_YELLOW);
  ecran.subtitle(texte, message, STEAMI_LIGHT);
  ecran.show();
}

// Une seule LED allumée, qui tourne avec la molette.
void anneauMolette(int position, int rouge, int vert, int bleu) {
  for (int i = 0; i < NB_LED; i++) {
    if (i == reste(position, NB_LED)) {
      anneau.setPixel(i, rouge, vert, bleu);
    } else {
      anneau.setPixel(i, 0, 0, 0);
    }
  }
  anneau.show();
}

// Tire le code au hasard. L'instant du premier geste change à chaque partie :
// au démarrage de la carte, le code serait souvent le même.
void tirerLeCode() {
  randomSeed(micros());
  for (int i = 0; i < NB_CHIFFRES; i++) {
    code[i] = random(10);
  }
  codeTire = true;
}

// Le joueur cherche les trois chiffres du code.
void chercherLeCode() {
  codeTire = false;
  nbTrouves = 0;
  int precedent = AUCUN;
  while (nbTrouves < NB_CHIFFRES) {
    if (attendreMolette()) {
      precedent = AUCUN;
    }
    float position = molette.position();
    if (isnan(position)) {  // pas de réponse : relire
      continue;
    }
    int crans = (int)position;
    int chiffre = reste(crans, 20) / 2;  // 2 crans par chiffre, 20 par tour
    if (chiffre != precedent) {
      if (!codeTire && precedent != AUCUN) {  // la molette vient de tourner
        tirerLeCode();
      }
      precedent = chiffre;
      if (codeTire && chiffre == code[nbTrouves]) {
        tone(SPEAKER, 3000, 10);  // le clic du bon chiffre
      }
      anneauMolette(crans, 255, 160, 0);
      afficher(chiffre, "Tourner, appuyer");
    }
    if (molette.wasPressed()) {
      if (!codeTire) {  // un appui sans avoir tourné
        tirerLeCode();
      }
      if (chiffre == code[nbTrouves]) {
        trouves[nbTrouves] = chiffre;
        nbTrouves++;
        tone(SPEAKER, 1500, 80);
      } else {
        nbTrouves = 0;  // erreur : tout est à refaire
        tone(SPEAKER, 150, 400);
        anneau.fill(255, 0, 0);
        delay(400);
      }
      precedent = AUCUN;
    }
    delay(20);
  }
}

// Le code est trouvé : il manque la clé.
void attendreLaCle() {
  int dernier = trouves[NB_CHIFFRES - 1];
  afficher(dernier, "Approcher la clé");
  aimant.wasDetected();  // oublier un aimant passé avant
  while (!aimant.wasDetected()) {
    if (attendreAimant()) {
      afficher(dernier, "Approcher la clé");
    }
    delay(50);
  }
}

void afficherOuvert() {
  ecran.clear();
  ecran.face(SteamiFace::HAPPY, STEAMI_GREEN);
  ecran.subtitle("OUVERT !", STEAMI_GREEN);
  ecran.show();
}

void ouvrir() {
  afficherOuvert();
  for (int i = 0; i < 8; i++) {  // la mélodie, deux fois
    anneauMolette(i, 0, 255, 0);
    tone(SPEAKER, MELODIE[i % 4], 120);
    delay(130);
  }
  anneau.fill(0, 255, 0);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  attendreMolette();
  attendreAimant();
  attendreAnneau();
}

// Une partie
void loop() {
  molette.wasPressed();  // oublier un appui fait avant la partie
  chercherLeCode();
  attendreLaCle();
  ouvrir();
  while (!molette.wasPressed()) {  // un appui relance une partie
    if (attendreMolette()) {
      afficherOuvert();
    }
    delay(50);
  }
}
