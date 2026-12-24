// Petit projet : le jeu de la vie.
//
// Une grille de cellules, vivantes ou mortes, imaginée par le mathématicien
// John Conway. À chaque génération :
//
// - une cellule vivante survit si elle a deux ou trois voisines vivantes ;
// - une cellule morte naît si elle en a exactement trois.
//
// Ces deux règles suffisent pour faire apparaître des formes stables, d'autres
// qui clignotent, et d'autres qui se déplacent. A sème une nouvelle grille au
// hasard, B met en pause.
//
// Le programme compte à l'envers : chaque cellule vivante ajoute 1 au compte de
// ses huit voisines. Les cases mortes, bien plus nombreuses, ne coûtent presque
// rien.
//
// L'écran est rond et la grille carrée : les cellules des coins vivent aussi,
// mais hors de l'écran. Une forme peut donc surgir du bord.
//
// Pour aller plus loin : dessiner un planeur, avec les cases (1,0), (2,1),
// (0,2), (1,2) et (2,2), écrites (colonne, ligne).
//
// Matériel : l'écran et les boutons A et B de la carte, et son gyroscope pour
// que la première grille change à chaque départ. Toutes les révisions.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiGyroscope.h>

SteamiScreen ecran;
SteamiButtons boutons;
SteamiGyroscope gyroscope;

const int COTE = 24;  // cellules par ligne

bool vivantes[COTE][COTE];     // vivantes[ligne][colonne]
uint8_t voisines[COTE][COTE];  // combien de voisines vivantes, de 0 à 8
int numero = 0;                // la génération affichée
bool enPause = false;

// Sans cela, chaque départ donnerait la même grille. Même posée, la carte ne
// mesure jamais tout à fait la même rotation : ce bruit choisit le départ.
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

// Au départ, trois cellules sur dix environ sont vivantes.
void semer() {
  for (int ligne = 0; ligne < COTE; ligne++) {
    for (int colonne = 0; colonne < COTE; colonne++) {
      vivantes[ligne][colonne] = random(32768) / 32768.0f < 0.3f;
    }
  }
  numero = 0;
}

// Ajoute 1 au compte des huit voisines d'une cellule vivante.
void compterChezLesVoisines(int ligne, int colonne) {
  for (int dl = -1; dl <= 1; dl++) {
    for (int dc = -1; dc <= 1; dc++) {
      if (dl != 0 || dc != 0) {
        // Les bords se rejoignent : la droite touche la gauche, le haut le bas
        voisines[(ligne + dl + COTE) % COTE][(colonne + dc + COTE) % COTE]++;
      }
    }
  }
}

// Compter les voisines de chaque case, puis appliquer les deux règles.
void calculerGeneration() {
  memset(voisines, 0, sizeof(voisines));
  for (int ligne = 0; ligne < COTE; ligne++) {
    for (int colonne = 0; colonne < COTE; colonne++) {
      if (vivantes[ligne][colonne]) {
        compterChezLesVoisines(ligne, colonne);
      }
    }
  }
  for (int ligne = 0; ligne < COTE; ligne++) {
    for (int colonne = 0; colonne < COTE; colonne++) {
      int n = voisines[ligne][colonne];
      vivantes[ligne][colonne] = n == 3 || (n == 2 && vivantes[ligne][colonne]);
    }
  }
  numero++;
}

int compterVivantes() {
  int total = 0;
  for (int ligne = 0; ligne < COTE; ligne++) {
    for (int colonne = 0; colonne < COTE; colonne++) {
      total += vivantes[ligne][colonne];
    }
  }
  return total;
}

void dessiner() {
  int taille = ecran.width() / COTE;
  int marge = (ecran.width() - COTE * taille) / 2;  // pour centrer la grille
  ecran.clear();
  for (int ligne = 0; ligne < COTE; ligne++) {
    for (int colonne = 0; colonne < COTE; colonne++) {
      if (vivantes[ligne][colonne]) {
        int x = marge + colonne * taille;
        int y = marge + ligne * taille;
        ecran.rect(x, y, taille - 1, taille - 1, STEAMI_GREEN, true);
      }
    }
  }
  char texte[12];
  snprintf(texte, sizeof(texte), "%d", numero);
  ecran.subtitle(texte);
  ecran.show();
}

void annoncer() {
  Serial.print("Génération ");
  Serial.print(numero);
  Serial.print(" : ");
  Serial.print(compterVivantes());
  Serial.println(" cellules");
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  melangerLeHasard();
  semer();
}

void loop() {
  dessiner();
  if (boutons.wasPressed(SteamiButton::B)) {
    enPause = !enPause;
  }
  if (boutons.wasPressed(SteamiButton::A)) {
    // La grille semée sera dessinée telle quelle, avant la génération suivante
    annoncer();
    semer();
  } else if (!enPause) {
    calculerGeneration();
  }
  delay(50);
}
