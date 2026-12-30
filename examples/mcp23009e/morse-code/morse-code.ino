// D-PAD : le décodeur Morse.
//
// Écrire un texte en code Morse avec la croix, l'écran sous les yeux :
//   RIGHT appui court : un point
//   RIGHT appui long  : un tiret (400 ms ou plus)
//   LEFT              : terminer la lettre, la carte la traduit
//   UP                : ajouter une espace (nouveau mot)
//   DOWN              : effacer les signes en cours ; s'il n'y en a pas, la
//                       dernière lettre
// Au centre de l'écran, les points et les tirets de la lettre en cours, un
// tiret long comme trois points (les cinq derniers seulement : une lettre n'en
// a jamais plus de quatre) ; en dessous, la fin du texte déjà écrit. Au départ,
// l'écran rappelle le rôle de la croix.
//
// Le moniteur série (115200 bauds) écrit la même chose, avec le texte entier :
//   Point -> .
//   Tiret -> .-
//   Lettre : A
//   Texte  : A
// Un code inconnu donne « ? ».
//
// Matériel : la croix (D-PAD) et l'écran de la carte, sur toutes les
// révisions. Aucun montage. Si la croix ne répond pas, le croquis l'écrit et
// s'arrête.
//
// wasPressed() retient un appui fait pendant que l'écran se dessine : un point
// très bref n'est pas perdu. La durée est mesurée ensuite, tant que
// isPressed() est vrai.
// Jumeau du programme MicroPython mcp23009e/morse-code de micropython-steami-sample.

#include <SteamiButtons.h>
#include <SteamiScreen.h>

const uint32_t APPUI_LONG_MS = 400;
const int LETTRES_VISIBLES = 11;  // la fin du texte, qui tient en bas de l'écran rond

// Les codes des 26 lettres, de A à Z.
const char* const CODES[26] = {
  ".-", "-...", "-.-.", "-..", ".", "..-.", "--.",
  "....", "..", ".---", "-.-", ".-..", "--", "-.",
  "---", ".--.", "--.-", ".-.", "...", "-", "..-",
  "...-", ".--", "-..-", "-.--", "--..",
};

SteamiScreen ecran;
SteamiButtons boutons;
String symbole;  // les points et les tirets de la lettre en cours
String texte;

// Un rond par point, une barre par tiret, centrés sur l'écran.
void dessinerSymbole() {
  String signes = symbole.substring(max(0, (int)symbole.length() - 5));
  int nombre = signes.length();
  int cy = ecran.centerY();
  int r = ecran.radius() / 20;         // le rayon d'un point
  int largeur = 2 * r * (nombre - 1);  // les vides entre les signes
  for (int i = 0; i < nombre; i++) {
    largeur += signes[i] == '-' ? 6 * r : 2 * r;
  }
  int x = ecran.centerX() - largeur / 2;
  for (int i = 0; i < nombre; i++) {
    if (signes[i] == '-') {
      ecran.rect(x, cy - r, 6 * r, 2 * r, STEAMI_WHITE, true);
      x += 8 * r;
    } else {
      ecran.circle(x + r, cy, r, STEAMI_WHITE, true);
      x += 4 * r;
    }
  }
}

void afficher() {
  ecran.clear();
  ecran.title("MORSE");
  if (symbole.length() > 0 || texte.length() > 0) {
    int debut = max(0, (int)texte.length() - LETTRES_VISIBLES);
    dessinerSymbole();
    ecran.subtitle(texte.substring(debut).c_str(), STEAMI_LIGHT);
  } else {
    ecran.text("DROITE : . -");
    ecran.subtitle("GAUCHE:lettre", "HAUT:espace", "BAS:effacer");
  }
  ecran.show();
}

// Attend que le bouton soit relâché ; rend la durée de l'appui, en millisecondes.
uint32_t dureeAppui(SteamiButton bouton) {
  uint32_t debut = millis();
  while (boutons.isPressed(bouton)) {
    delay(10);
  }
  return millis() - debut;
}

// La lettre d'un code, ou '?' s'il est inconnu.
char decoder(const String& code) {
  for (int i = 0; i < 26; i++) {
    if (code == CODES[i]) {
      return 'A' + i;
    }
  }
  return '?';
}

// Écrit un intitulé puis une valeur sur une ligne du moniteur série.
void ecrire(const char* intitule, const String& valeur) {
  Serial.print(intitule);
  Serial.println(valeur);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  if (!boutons.begin()) {
    Serial.print("D-PAD absent : ");
    Serial.println(boutons.error());
    while (true) {
      delay(1000);
    }
  }
  Serial.println("Saisie en code Morse");
  Serial.println("RIGHT court = point");
  Serial.println("RIGHT long  = tiret");
  Serial.println("LEFT        = valider la lettre");
  Serial.println("UP          = espace");
  Serial.println("DOWN        = effacer le symbole en cours, sinon la dernière lettre");
  afficher();
}

void loop() {
  if (boutons.wasPressed(SteamiButton::RIGHT)) {
    if (dureeAppui(SteamiButton::RIGHT) >= APPUI_LONG_MS) {
      symbole += '-';
      ecrire("Tiret -> ", symbole);
    } else {
      symbole += '.';
      ecrire("Point -> ", symbole);
    }
    afficher();
  }

  if (boutons.wasPressed(SteamiButton::LEFT) && symbole.length() > 0) {
    char lettre = decoder(symbole);
    texte += lettre;
    symbole = "";
    ecrire("Lettre : ", String(lettre));
    ecrire("Texte  : ", texte);
    afficher();
  }

  if (boutons.wasPressed(SteamiButton::UP)) {
    texte += ' ';
    ecrire("Texte  : ", texte);
    afficher();
  }

  if (boutons.wasPressed(SteamiButton::DOWN)) {
    if (symbole.length() > 0) {
      symbole = "";
      Serial.println("Symbole en cours effacé");
    } else {
      texte = texte.substring(0, max(0, (int)texte.length() - 1));
      ecrire("Texte  : ", texte);
    }
    afficher();
  }

  delay(10);
}
