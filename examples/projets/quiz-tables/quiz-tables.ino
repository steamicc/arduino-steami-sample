// Petit projet : un quiz des tables de multiplication.
//
// Dix multiplications, deux réponses : A choisit celle de gauche, B celle de
// droite. L'arc autour de l'écran montre le temps qui reste. À la fin, le score
// et un visage ; A relance une partie.
//
// La mauvaise réponse n'est pas prise au hasard : c'est la bonne, plus ou moins
// un des deux nombres. Elle ressemble donc à une vraie erreur, comme 42 au lieu
// de 48 pour 6 x 8.
//
// Pour aller plus loin : ne réviser qu'une table, en remplaçant le premier
// nombre, ou raccourcir le temps quand le joueur répond bien.
//
// Matériel : les boutons A et B, la LED, l'écran et le buzzer de la carte, et
// son gyroscope pour que la première question change à chaque départ. Toutes les
// révisions.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiLed.h>
#include <SteamiGyroscope.h>

SteamiScreen ecran;
SteamiButtons boutons;
SteamiLed led;
SteamiGyroscope gyroscope;

const int QUESTIONS = 10;
const long TEMPS_MS = 8000;  // pour répondre

struct Question {
  char texte[8];  // par exemple "6x8"
  int produit;
  int gauche, droite;  // les deux réponses proposées
  SteamiButton bonne;  // le bouton de la bonne réponse
};

// Sans cela, chaque départ donnerait la même première question. Même posée, la
// carte ne mesure jamais tout à fait la même rotation : ce bruit choisit le
// départ.
void melangerLeHasard() {
  unsigned long graine = micros();
  if (gyroscope.begin()) {
    for (int i = 0; i < 8; i++) {
      SteamiVector rotation = gyroscope.read();
      if (!isnan(rotation.x)) {
        graine = graine * 31 + (long)(rotation.x * 1000);
        graine = graine * 31 + (long)(rotation.y * 1000);
        graine = graine * 31 + (long)(rotation.z * 1000);
      }
      delay(10);
    }
  }
  randomSeed(graine);
}

// Un texte centré, à x et y centièmes de la largeur de l'écran depuis son
// centre. Tout compter en centièmes avant de diviser évite les nombres
// négatifs.
void ecrire(const char* texte, int x, int y, SteamiRgb couleur, int taille) {
  int milieu = (100 * ecran.centerX() + x * ecran.width()) / 100;
  int haut = (100 * ecran.centerY() + y * ecran.width()) / 100;
  ecran.text(texte, milieu - ecran.textWidth(texte, taille) / 2, haut, couleur, taille);
}

void ecrireNombre(int nombre, int x, int y) {
  char texte[12];
  snprintf(texte, sizeof(texte), "%d", nombre);
  ecrire(texte, x, y, STEAMI_WHITE, 2);
}

Question inventer() {
  Question q;
  int a = random(2, 10);
  int b = random(2, 10);
  int signe = random(2) == 0 ? -1 : 1;
  int ecart = random(2) == 0 ? a : b;
  snprintf(q.texte, sizeof(q.texte), "%dx%d", a, b);
  q.produit = a * b;
  int erreur = q.produit + signe * ecart;
  if (random(2) == 0) {
    q.bonne = SteamiButton::A;
    q.gauche = q.produit;
    q.droite = erreur;
  } else {
    q.bonne = SteamiButton::B;
    q.gauche = erreur;
    q.droite = q.produit;
  }
  return q;
}

void dessinerQuestion(const Question& q, long reste) {
  ecran.clear();
  ecran.gauge(reste / 1000.0f, 0, TEMPS_MS / 1000,
              reste > TEMPS_MS / 4 ? STEAMI_YELLOW : STEAMI_RED);
  ecrire(q.texte, 0, -24, STEAMI_WHITE, 2);
  ecrireNombre(q.gauche, -20, -2);
  ecrireNombre(q.droite, 20, -2);
  ecrire("A", -20, 14, STEAMI_GRAY, 1);
  ecrire("B", 20, 14, STEAMI_GRAY, 1);
  ecran.show();
}

// Le bouton choisi, A ou B, ou NONE si le temps est écoulé.
SteamiButton poser(const Question& q) {
  boutons.wasPressed(SteamiButton::A);  // oublier un appui fait trop tôt
  boutons.wasPressed(SteamiButton::B);
  unsigned long debut = millis();
  while (true) {
    long reste = TEMPS_MS - (long)(millis() - debut);
    if (reste <= 0) {
      return SteamiButton::NONE;
    }
    dessinerQuestion(q, reste);
    // Lire les boutons plusieurs fois entre deux dessins
    for (int i = 0; i < 5; i++) {
      if (boutons.wasPressed(SteamiButton::A)) {
        return SteamiButton::A;
      }
      if (boutons.wasPressed(SteamiButton::B)) {
        return SteamiButton::B;
      }
      delay(20);
    }
  }
}

void corriger(bool juste, const Question& q) {
  char texte[20];
  snprintf(texte, sizeof(texte), "%s=%d", q.texte, q.produit);
  led.on(juste ? SteamiLed::GREEN : SteamiLed::RED);
  tone(SPEAKER, juste ? 1320 : 220, 200);
  ecran.clear();
  ecran.title(juste ? "Juste !" : "Non");
  ecran.text(texte, SteamiAt::CENTER, juste ? STEAMI_GREEN : STEAMI_RED, 2);
  ecran.show();
  delay(1500);
  led.off();
}

// Une partie de dix questions ; renvoie le score.
int jouer() {
  int score = 0;
  for (int numero = 0; numero < QUESTIONS; numero++) {
    Question q = inventer();
    Serial.printf("%s ? A %d  B %d\n", q.texte, q.gauche, q.droite);

    bool juste = poser(q) == q.bonne;
    randomSeed(micros());  // l'instant de la réponse change les questions suivantes
    if (juste) {
      score++;
    }
    Serial.printf("%s : %d\n", juste ? "Juste" : "Non", q.produit);
    corriger(juste, q);
  }
  return score;
}

SteamiFace visage(int score) {
  if (score >= 8) {
    return SteamiFace::HAPPY;
  }
  if (score >= 5) {
    return SteamiFace::SURPRISED;
  }
  return SteamiFace::SAD;
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  melangerLeHasard();
}

void loop() {
  int score = jouer();
  Serial.printf("Score : %d sur %d\n", score, QUESTIONS);
  char texte[24];
  snprintf(texte, sizeof(texte), "%d sur %d", score, QUESTIONS);
  ecran.clear();
  ecran.title(texte);
  ecran.face(visage(score), true);
  ecran.subtitle("A : rejouer");
  ecran.show();
  boutons.wasPressed(SteamiButton::A);  // oublier un appui fait pendant la correction
  while (!boutons.wasPressed(SteamiButton::A)) {
    delay(50);
  }
}
