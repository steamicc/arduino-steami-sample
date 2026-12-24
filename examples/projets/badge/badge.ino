// Petit projet : un badge animé.
//
// Affiche un nom, entouré de points de couleur qui tournent. A change de
// couleur, B ajoute ou retire le visage. Posée écran vers le bas, la carte
// éteint son dessin ; elle le reprend quand on la retourne.
//
// Écrire son nom à la place de NOM, huit lettres au plus. Sur l'écran de 128
// pixels (V1a et V1b), il s'écrit en grand jusqu'à six lettres, et en petit
// au-delà.
//
// Pour aller plus loin : ajouter une ligne avec sa classe ou son métier, ou
// envoyer la carte dire bonjour par radio aux badges voisins.
//
// Matériel : l'écran, l'accéléromètre et les boutons A et B de la carte, sur
// toutes les révisions. Sur batterie pour la porter.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiAccelerometer.h>

SteamiScreen ecran;
SteamiButtons boutons;
SteamiAccelerometer accelerometre;

const char NOM[] = "Camille";
const int NOMBRE_COULEURS = 5;
const SteamiRgb COULEURS[NOMBRE_COULEURS] = {
  STEAMI_YELLOW, STEAMI_GREEN, STEAMI_RED, STEAMI_BLUE, STEAMI_WHITE,
};
const int POINTS = 12;

struct Place {
  int x, y;
};

Place places[POINTS];
int echelle;     // la taille du nom : 2 en grand, 1 en petit
int numero = 0;  // la couleur choisie
bool visage = false;
int image = 0;

// Calculer une fois la place des points : cosinus et sinus prennent du temps.
// Un double est plus précis qu'un float : chaque point tombe sur le bon pixel.
void calculerPlaces() {
  double rayon = 0.88 * ecran.radius();
  for (int i = 0; i < POINTS; i++) {
    double angle = radians(i * 360.0 / POINTS);
    places[i].x = ecran.centerX() + rayon * cos(angle);
    places[i].y = ecran.centerY() + rayon * sin(angle);
  }
}

// En grand si le nom tient entre les points de gauche et de droite, sinon en petit.
void choisirEchelle() {
  echelle = ecran.textWidth(NOM, 2) < 1.6 * ecran.radius() ? 2 : 1;
}

// Trois points allumés sur douze, qui avancent d'un cran par image.
void dessinerPoints(SteamiRgb couleur) {
  int rayon = ecran.radius() / 15;
  for (int i = 0; i < POINTS; i++) {
    bool allume = (i - image) % 4 == 0;
    ecran.circle(places[i].x, places[i].y, rayon, allume ? couleur : STEAMI_DARK, true);
  }
}

void dessinerNom(SteamiRgb couleur) {
  if (visage) {
    ecran.title(NOM, couleur);
    ecran.face(SteamiFace::HAPPY, true, couleur);
  } else {
    ecran.text(NOM, SteamiAt::CENTER, couleur, echelle);
  }
}

bool ecranVersLeBas() {
  return strcmp(accelerometre.orientation(), "SCREEN_DOWN") == 0;
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  accelerometre.begin();
  calculerPlaces();
  choisirEchelle();
  Serial.print("Badge de ");
  Serial.println(NOM);
}

void loop() {
  if (boutons.wasPressed(SteamiButton::A)) {
    numero = (numero + 1) % NOMBRE_COULEURS;
  }
  if (boutons.wasPressed(SteamiButton::B)) {
    visage = !visage;
  }

  ecran.clear();
  if (!ecranVersLeBas()) {
    dessinerPoints(COULEURS[numero]);
    dessinerNom(COULEURS[numero]);
    image++;
  }
  ecran.show();
  delay(120);
}
