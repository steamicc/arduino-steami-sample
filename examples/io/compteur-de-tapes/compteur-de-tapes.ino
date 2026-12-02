// Compteur de tapes : chaque tape brève sur l'un des 7 boutons est comptée et
// affichée en direct à l'écran, pendant 20 secondes.
//
// Après un compte à rebours 3-2-1, l'écran montre le nombre de tapes de A, B,
// MENU et des quatre directions du D-PAD, et les secondes restantes. À la fin,
// il garde les totaux ; un appui sur MENU recommence. Chaque tape et les totaux
// partent aussi sur le port série (115200 bauds).
//
// getPresses() compte toutes les tapes faites depuis sa dernière lecture, même
// pendant que l'écran se redessine ; wasPressed() n'en rendrait qu'une.
// Ni LED ni buzzer.

#include <SteamiScreen.h>
#include <SteamiButtons.h>

const uint32_t DUREE_MS = 20000;     // durée du comptage
const int NB_BOUTONS = 7;
const SteamiButton BOUTONS[NB_BOUTONS] = {
  SteamiButton::A, SteamiButton::B, SteamiButton::MENU,
  SteamiButton::UP, SteamiButton::DOWN, SteamiButton::LEFT, SteamiButton::RIGHT,
};
const char* const NOMS[NB_BOUTONS] = {"A", "B", "MENU", "HAUT", "BAS", "GAUCHE", "DROITE"};

SteamiScreen ecran;
SteamiButtons boutons;
unsigned int tapes[NB_BOUTONS];

// Une ligne centrée ; y128 est sa hauteur sur l'écran de 128 px, mise à
// l'échelle de l'écran de la carte (240 px sur la V1c).
void ligne(const char* s, int y128, SteamiRgb couleur = STEAMI_WHITE) {
  int x = (ecran.width() - ecran.textWidth(s)) / 2;
  ecran.text(s, x, (int16_t)(y128 * ecran.width() / 128), couleur);
}

// Le titre, une ligne par bouton (en gris tant qu'il n'a aucune tape) et une
// ou deux lignes en bas de l'écran (bas2 vaut nullptr pour une seule).
void afficherTapes(const char* titre, const char* bas1, const char* bas2, SteamiRgb couleurBas) {
  ecran.clear();
  ecran.title(titre, STEAMI_WHITE);
  char s[16];
  for (int i = 0; i < NB_BOUTONS; i++) {
    snprintf(s, sizeof s, "%-6s %3u", NOMS[i], tapes[i]);
    ligne(s, 30 + 9 * i, tapes[i] > 0 ? STEAMI_WHITE : STEAMI_GRAY);
  }
  ecran.subtitle(bas1, bas2, couleurBas);
  ecran.show();
}

void compteARebours() {
  for (int n = 3; n >= 1; n--) {
    const uint32_t debut = millis();
    ecran.clear();
    ecran.title("Compteur");
    ligne("Prêt ?", 36);
    ecran.value(n, nullptr, SteamiAt::CENTER, nullptr, STEAMI_YELLOW, 3);  // grand, au centre
    ecran.subtitle("Taper sur", "les 7 boutons", STEAMI_LIGHT);
    ecran.show();
    while (millis() - debut < 1000) {  // un chiffre par seconde, dessin compris
      delay(10);
    }
  }
}

// Lit les 7 boutons et ajoute leurs nouvelles tapes ; vrai si un compte a changé.
bool lireBoutons() {
  bool change = false;
  for (int i = 0; i < NB_BOUTONS; i++) {
    uint8_t n = boutons.getPresses(BOUTONS[i]);  // tapes depuis la lecture précédente
    if (n == 0) {
      continue;
    }
    tapes[i] += n;
    change = true;
    Serial.print(NOMS[i]);
    Serial.print(" : ");
    Serial.print(tapes[i]);
    if (n > 1) {
      Serial.print(" (+");
      Serial.print(n);
      Serial.print(")");
    }
    Serial.println();
  }
  return change;
}

void compter() {
  for (int i = 0; i < NB_BOUTONS; i++) {
    tapes[i] = 0;
    boutons.getPresses(BOUTONS[i]);  // oublie les tapes faites pendant le compte à rebours
  }
  Serial.println("C'est parti : 20 s");
  const uint32_t debut = millis();
  int resteAffiche = -1;
  for (;;) {
    const uint32_t ecoule = millis() - debut;
    // Lu avant le test de fin : les tapes faites pendant le dernier dessin comptent.
    const bool change = lireBoutons();
    if (ecoule >= DUREE_MS) {
      break;
    }
    const int reste = (int)((DUREE_MS - ecoule + 999) / 1000);
    // Le dessin est lent : seulement quand un compte change ou une fois par seconde.
    if (change || reste != resteAffiche) {
      resteAffiche = reste;
      char bas[16];
      snprintf(bas, sizeof bas, "reste %d s", reste);
      afficherTapes("Tapes", bas, nullptr, STEAMI_YELLOW);
    }
    delay(5);
  }
}

void terminer() {
  unsigned int total = 0;
  Serial.println("Totaux :");
  for (int i = 0; i < NB_BOUTONS; i++) {
    total += tapes[i];
    Serial.print("  ");
    Serial.print(NOMS[i]);
    Serial.print(" : ");
    Serial.println(tapes[i]);
  }
  Serial.print("Total : ");
  Serial.println(total);
  Serial.println("MENU pour recommencer");

  char titre[16];
  snprintf(titre, sizeof titre, "Total : %u", total);
  afficherTapes(titre, "MENU pour", "rejouer", STEAMI_GREEN);
  while (boutons.waitForPress() != SteamiButton::MENU) {
    // un autre bouton ne fait rien : les totaux restent à l'écran
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();                     // l'écran d'abord : il lui faut beaucoup de mémoire
  boutons.begin();
  Serial.println("Compteur de tapes : 20 s pour taper sur les 7 boutons");
}

void loop() {
  compteARebours();
  compter();
  terminer();
}
