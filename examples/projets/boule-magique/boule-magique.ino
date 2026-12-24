// Petit projet : une boule magique.
//
// Penser à une question dont la réponse est oui ou non, poser la carte écran
// vers le bas, puis la retourner : une réponse apparaît peu à peu, comme si
// elle remontait à la surface.
//
// L'accéléromètre dit quelle face regarde le bas. Le programme attend d'abord
// SCREEN_DOWN, puis SCREEN_UP : c'est le passage de l'un à l'autre qui compte,
// pas la position seule.
//
// Pour aller plus loin : écrire ses propres réponses, ou faire en sorte que la
// même réponse ne sorte pas deux fois de suite.
//
// Matériel : l'accéléromètre et l'écran de la carte, sur toutes les révisions.

#include <SteamiScreen.h>
#include <SteamiAccelerometer.h>

SteamiScreen ecran;
SteamiAccelerometer accelerometre;

struct Reponse {
  const char* ligne1;
  const char* ligne2;  // "" quand une seule ligne suffit
};

// Une ou deux lignes de dix lettres au plus : c'est la largeur du triangle
// (sur un écran de 128 pixels, les plus longues dépassent un peu)
const Reponse REPONSES[] = {
  {"Oui", ""},
  {"Non", ""},
  {"Bien sûr", ""},
  {"Peut-être", ""},
  {"Jamais", "de la vie"},
  {"Les astres", "disent oui"},
  {"Demande", "plus tard"},
  {"Ne compte", "pas dessus"},
};
const int NOMBRE_DE_REPONSES = sizeof(REPONSES) / sizeof(REPONSES[0]);

// Du bleu du triangle, où le texte ne se voit pas, jusqu'au blanc
const SteamiRgb COULEURS[] = {STEAMI_BLUE, STEAMI_DARK, STEAMI_GRAY, STEAMI_LIGHT, STEAMI_WHITE};

bool retournee = false;  // vrai quand l'écran a regardé le bas

bool aDeuxLignes(Reponse reponse) {
  return reponse.ligne2[0] != '\0';
}

void ecrireLigne(const char* ligne, int y, SteamiRgb couleur) {
  ecran.text(ligne, ecran.centerX() - ecran.textWidth(ligne) / 2, y, couleur);
}

void dessiner(Reponse reponse, SteamiRgb couleur) {
  int cx = ecran.centerX();
  int cy = ecran.centerY();
  int r = ecran.radius();
  ecran.clear();
  ecran.triangle(cx, cy + 3 * r / 4, cx - 3 * r / 4, cy - r / 2, cx + 3 * r / 4, cy - r / 2,
                 STEAMI_BLUE, true);
  int lignes = aDeuxLignes(reponse) ? 2 : 1;
  int hauteur = ecran.textHeight() * 5 / 4;
  int y = cy - r / 5 - lignes * hauteur / 2;
  ecrireLigne(reponse.ligne1, y, couleur);
  if (aDeuxLignes(reponse)) {
    ecrireLigne(reponse.ligne2, y + hauteur, couleur);
  }
  ecran.show();
}

void repondre() {
  randomSeed(micros());  // l'instant où l'on retourne la carte change toujours
  Reponse reponse = REPONSES[random(NOMBRE_DE_REPONSES)];
  Serial.print("Réponse : ");
  Serial.print(reponse.ligne1);
  if (aDeuxLignes(reponse)) {
    Serial.print(" ");
    Serial.print(reponse.ligne2);
  }
  Serial.println();
  for (SteamiRgb couleur : COULEURS) {
    dessiner(reponse, couleur);
    delay(250);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  accelerometre.begin();
  ecran.clear();
  ecran.title("Une question ?");
  ecran.text("Retourne-moi");
  ecran.show();
  Serial.println("Poser la carte écran vers le bas, puis la retourner");
}

void loop() {
  const char* position = accelerometre.orientation();
  if (strcmp(position, "SCREEN_DOWN") == 0) {
    retournee = true;
  } else if (strcmp(position, "SCREEN_UP") == 0 && retournee) {
    retournee = false;
    repondre();
  }
  delay(50);
}
