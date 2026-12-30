// Petit projet : le jeu de réflexes.
//
// Dix fois de suite, l'écran donne un ordre, et la carte mesure le temps mis
// pour obéir :
//   PENCHER   pencher la carte du côté indiqué, à gauche ou à droite
//   APPUYER   appuyer sur la flèche indiquée de la croix
//   COUVRIR   approcher la main du capteur de distance
// Sans réponse après 5 secondes, la manche compte 5000 ms. À la fin, la moyenne
// et le meilleur temps ; A relance une partie. Le moniteur série (115200 bauds)
// écrit une ligne par manche :
//   Manche 1 : PENCHER à gauche, 640 ms
//
// L'ordre suivant ne vient que si la carte est restée au repos : à plat, sans
// doigt sur la croix ni main devant le capteur. Garder la carte penchée
// d'avance ne sert donc à rien. L'attente est tirée au hasard, pour que l'on ne
// puisse pas deviner l'instant.
//
// Une main posée sur le capteur donne 0, comme si rien n'était là : c'est la
// main qui approche, à moins de 10 cm, qui compte. Le capteur mesure environ 25
// fois par seconde, le temps de COUVRIR est donc connu à 40 ms près.
//
// Pour aller plus loin : compter 5000 ms aussi quand on appuie sur la mauvaise
// flèche.
//
// Matériel : l'accéléromètre, le capteur de distance, la croix, l'écran, le
// buzzer et le bouton A de la carte, sur toutes les révisions.
// Jumeau du programme MicroPython projets/reflexes de micropython-steami-sample.

#include <SteamiAccelerometer.h>
#include <SteamiButtons.h>
#include <SteamiDistance.h>
#include <SteamiScreen.h>

const int MANCHES = 10;
const int LIMITE_MS = 5000;
const int MAIN_MM = 100;    // une main plus proche couvre le capteur
const float PENCHE = 0.4f;  // en g : environ 25 degrés

enum Action { PENCHER, APPUYER, COUVRIR };
const char* const NOMS[3] = {"PENCHER", "APPUYER", "COUVRIR"};

const SteamiButton FLECHES[4] = {
  SteamiButton::LEFT, SteamiButton::RIGHT, SteamiButton::UP, SteamiButton::DOWN};
// Le nom de chaque flèche, puis celui de l'ordre COUVRIR
const char* const COTES[5] = {"à gauche", "à droite", "en haut", "en bas", "le capteur"};
const int GAUCHE = 0;
const int CAPTEUR = 4;

SteamiScreen ecran;
SteamiButtons boutons;
SteamiAccelerometer accelerometre;
SteamiDistance distance;

bool estCouvert() {
  int mm = distance.read();
  return mm > 0 && mm < MAIN_MM;
}

bool estAuRepos() {
  SteamiVector a = accelerometre.read();
  if (fabsf(a.x) > PENCHE / 2 || fabsf(a.y) > PENCHE / 2 || estCouvert()) {
    return false;
  }
  for (SteamiButton fleche : FLECHES) {
    if (boutons.isPressed(fleche)) {
      return false;
    }
  }
  return true;
}

// Attend que la carte reste au repos pendant une durée tirée au hasard.
void attendreRepos() {
  ecran.clear();
  ecran.text("Attention...");
  ecran.subtitle("Carte à plat", "mains à côté");
  ecran.show();
  uint32_t attente = random(1500, 4001);
  uint32_t debut = millis();
  while (millis() - debut < attente) {
    if (!estAuRepos()) {
      debut = millis();
    }
    delay(10);
  }
  for (SteamiButton fleche : FLECHES) {
    boutons.wasPressed(fleche);  // oublier les appuis faits trop tôt
  }
}

void dessinerOrdre(int action, int cote) {
  int cx = ecran.centerX();
  int cy = ecran.centerY();
  int d = ecran.radius() / 3;
  ecran.clear();
  if (action == PENCHER) {
    // Une pente qui descend du côté à pencher
    int haut = cote == GAUCHE ? cx + d : cx - d;
    ecran.title(NOMS[action], STEAMI_YELLOW);
    ecran.triangle(cx - d, cy + d / 2, cx + d, cy + d / 2, haut, cy - d / 2, STEAMI_YELLOW, true);
  } else if (action == APPUYER) {
    // Une flèche, comme sur la croix : à gauche, à droite, en haut, en bas
    const int DX[4] = {-d, d, 0, 0};
    const int DY[4] = {0, 0, -d, d};
    int dx = DX[cote];
    int dy = DY[cote];
    ecran.title(NOMS[action], STEAMI_GREEN);
    ecran.triangle(cx + dx, cy + dy, cx + dy, cy + dx, cx - dy, cy - dx, STEAMI_GREEN, true);
  } else {
    ecran.title(NOMS[action], STEAMI_BLUE);
    ecran.circle(cx, cy, d, STEAMI_BLUE, true);
  }
  ecran.subtitle(COTES[cote]);
  ecran.show();
}

bool aObei(int action, int cote) {
  if (action == PENCHER) {
    float y = accelerometre.y();  // positif quand la carte penche à droite
    return cote == GAUCHE ? y < -PENCHE : y > PENCHE;
  }
  if (action == APPUYER) {
    return boutons.wasPressed(FLECHES[cote]);
  }
  return estCouvert();
}

// Donne un ordre ; renvoie le temps de réaction, en millisecondes.
int jouerManche(int numero) {
  int action = random(3);
  int cote = CAPTEUR;
  if (action == PENCHER) {
    cote = random(2);
  } else if (action == APPUYER) {
    cote = random(4);
  }

  attendreRepos();
  dessinerOrdre(action, cote);
  uint32_t debut = millis();
  int temps = 0;
  while (temps < LIMITE_MS && !aObei(action, cote)) {
    delay(5);
    temps = millis() - debut;
  }
  temps = min((int)(millis() - debut), LIMITE_MS);

  char ligne[64];
  snprintf(ligne, sizeof(ligne), "Manche %d : %s %s, %d ms", numero, NOMS[action], COTES[cote],
           temps);
  Serial.println(ligne);
  bool reussi = temps < LIMITE_MS;
  tone(SPEAKER, reussi ? 880 : 150, 150);
  snprintf(ligne, sizeof(ligne), "%d / %d", numero, MANCHES);
  ecran.clear();
  ecran.title(reussi ? "Bravo" : "Trop tard", reussi ? STEAMI_GREEN : STEAMI_RED);
  ecran.value(temps, "ms");
  ecran.subtitle(ligne);
  ecran.show();
  delay(1200);
  return temps;
}

void attendreA() {
  boutons.wasPressed(SteamiButton::A);  // oublier un appui fait pendant la partie
  while (!boutons.wasPressed(SteamiButton::A)) {
    delay(20);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  bool pret = boutons.begin();
  pret = accelerometre.begin() && pret;
  pret = distance.begin() && pret;
  if (!pret) {
    Serial.println("Un capteur ne répond pas");
    while (true) {
      delay(1000);
    }
  }
  distance.setFast();
  ecran.clear();
  ecran.title("Réflexes");
  ecran.text("A : partir");
  ecran.subtitle("Pencher", "appuyer", "couvrir");
  ecran.show();
  Serial.println("A : partir");
}

void loop() {
  attendreA();
  randomSeed(micros());  // l'instant de l'appui change à chaque partie
  long total = 0;
  int meilleur = LIMITE_MS;
  for (int numero = 1; numero <= MANCHES; numero++) {
    int temps = jouerManche(numero);
    total += temps;
    meilleur = min(meilleur, temps);
  }

  int moyenne = total / MANCHES;
  char ligne[64];
  snprintf(ligne, sizeof(ligne), "Moyenne : %d ms, meilleur : %d ms", moyenne, meilleur);
  Serial.println(ligne);
  snprintf(ligne, sizeof(ligne), "Meilleur %d", meilleur);
  ecran.clear();
  ecran.title("Moyenne");
  ecran.value(moyenne, "ms");
  ecran.subtitle(ligne, "A : rejouer");
  ecran.show();
}
