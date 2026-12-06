// Activité « Faire clignoter les LED », portée du programme MicroPython activites/led-blink :
// https://github.com/steamicc/micropython-steami-sample/blob/v1.0.0/examples/activites/led-blink/main.py
//
// Fait clignoter en boucle les LED de la carte : chaque LED seule (rouge,
// verte, bleue), puis chaque paire (rouge et verte, rouge et bleue, verte et
// bleue), puis les trois ensemble. Chaque étape dure une seconde : une
// demi-seconde allumée, une demi-seconde éteinte. L'écran affiche
// « LED Allumée(s) » et la ou les couleurs allumées, au centre.
//
// Le texte est centré ligne par ligne et passe à la ligne entre deux mots
// quand il est trop large ; sur l'écran rond de 240 px, une marge le garde
// dans le cercle.

#include <SteamiScreen.h>

const unsigned long DUREE_MS = 500;  // allumé puis éteint, chacun

SteamiScreen ecran;

// Mise à l'échelle des positions données pour l'écran de 128 px
// (u() du programme MicroPython) : 240 px sur la V1c.
int16_t u(int16_t v128) {
  return v128 * ecran.width() / 128;
}

// Facteur d'échelle de l'écran (k du programme MicroPython) : 1 sur 128 px,
// 2 sur 240 px.
int16_t k() {
  return ecran.width() >= 240 ? 2 : 1;
}

// Une ligne de texte toutes les hauteurs de caractère + 2k px ; le titre en
// u(50), la liste deux lignes plus bas.
int16_t hauteurLigne() {
  return ecran.textHeight() + 2 * k();
}

int16_t haut() {
  return u(50);
}

void ligneCentree(const char* s, int16_t y) {
  ecran.text(s, (ecran.width() - ecran.textWidth(s)) / 2, y);
}

// Affiche un texte centré à partir de la hauteur y, avec retour à la ligne
// entre les mots. Les accents sont dessinés par la police sur 240 px et
// ramenés à la lettre simple par la bibliothèque sur 128 px.
void texte(const char* t, int16_t y) {
  int16_t largeur = ecran.width();
  if (k() > 1) {
    largeur -= u(10);  // marge pour rester dans le cercle de l'écran rond
  }
  char ligne[48] = "";
  char essai[48];
  const char* mot = t;
  while (*mot != '\0') {
    const char* fin = strchr(mot, ' ');
    const size_t n = fin ? (size_t)(fin - mot) : strlen(mot);
    if (ligne[0] == '\0') {
      snprintf(essai, sizeof essai, "%.*s", (int)n, mot);
    } else {
      snprintf(essai, sizeof essai, "%s %.*s", ligne, (int)n, mot);
    }
    if (ligne[0] != '\0' && ecran.textWidth(essai) > largeur) {
      ligneCentree(ligne, y);  // le mot ne tient plus : il commence la ligne suivante
      y += hauteurLigne();
      snprintf(ligne, sizeof ligne, "%.*s", (int)n, mot);
    } else {
      strcpy(ligne, essai);
    }
    mot += n;
    while (*mot == ' ') {
      mot++;
    }
  }
  ligneCentree(ligne, y);  // la dernière ligne
}

// Affiche le titre et jusqu'à deux lignes de couleurs (l2 vaut nullptr pour
// une seule ligne).
void afficher(const char* l1, const char* l2) {
  ecran.clear();
  texte("LED Allumée(s)", haut());
  texte(l1, haut() + 2 * hauteurLigne());
  if (l2 != nullptr) {
    texte(l2, haut() + 3 * hauteurLigne());
  }
  ecran.show();
}

// Allume les n LED du tableau, attend, les éteint et attend encore.
void clignoter(const uint32_t* leds, size_t n) {
  for (size_t i = 0; i < n; i++) {
    digitalWrite(leds[i], HIGH);
  }
  delay(DUREE_MS);
  for (size_t i = 0; i < n; i++) {
    digitalWrite(leds[i], LOW);
  }
  delay(DUREE_MS);
}

void clignoterUne(uint32_t led, const char* couleur) {
  char s[24];
  snprintf(s, sizeof s, "- LED %s", couleur);
  afficher(s, nullptr);
  const uint32_t leds[] = {led};
  clignoter(leds, 1);
}

void clignoterDeux(uint32_t led1, uint32_t led2, const char* couleur1, const char* couleur2) {
  char s1[24];
  char s2[24];
  snprintf(s1, sizeof s1, "- LED %s", couleur1);
  snprintf(s2, sizeof s2, "- LED %s", couleur2);
  afficher(s1, s2);
  const uint32_t leds[] = {led1, led2};
  clignoter(leds, 2);
}

void clignoterToutes() {
  afficher("Toutes les LEDs", nullptr);
  const uint32_t leds[] = {LED_RED, LED_GREEN, LED_BLUE};
  clignoter(leds, 3);
}

void setup() {
  ecran.begin();  // l'écran d'abord : il lui faut beaucoup de mémoire
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);
}

void loop() {
  clignoterUne(LED_RED, "Rouge");
  clignoterUne(LED_GREEN, "Vert");
  clignoterUne(LED_BLUE, "Bleu");

  clignoterDeux(LED_RED, LED_GREEN, "Rouge", "Vert");
  clignoterDeux(LED_RED, LED_BLUE, "Rouge", "Bleu");
  clignoterDeux(LED_GREEN, LED_BLUE, "Vert", "Bleu");

  clignoterToutes();
}
