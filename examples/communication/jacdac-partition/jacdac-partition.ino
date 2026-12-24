// Partition à deux mains Jacdac : composer une mélodie de 8 notes avec deux
// curseurs identiques. L'un choisit la note (do à do aigu), l'autre sa durée
// (croche, noire ou blanche), et l'écran les affiche. Le bouton carré ajoute la
// note à la partition et la fait entendre ; chaque note enregistrée allume une
// LED de l'anneau, à la couleur de sa hauteur. Un appui sur le bouton rotatif
// joue toute la partition, LED après LED. Une neuvième note recommence une
// nouvelle partition.
//
// Au démarrage, le croquis demande de bouger le curseur des notes, puis celui
// des durées : choose() attache chaque objet au curseur que l'on a touché.
//
// Matériel : deux modules Slider, un module Keycap Button, un module Rotary
// Button et le module RGB Ring de KittenBot, branchés sur le connecteur Jacdac
// de la carte.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacSlider curseurNote;
JacdacSlider curseurDuree;
JacdacKeycapButton ajouter;
JacdacRotaryButton jouer;
JacdacRgbRing anneau;

struct Note {
  int hauteur;  // de 0 (do) à 7 (do aigu)
  int duree;    // 0 : croche, 1 : noire, 2 : blanche
};

struct Couleur {
  int rouge, vert, bleu;
};

const int NB_NOTES = 8;  // LED de l'anneau du kit A : une note par LED
const char* const NOMS[NB_NOTES] = {"Do", "Ré", "Mi", "Fa", "Sol", "La", "Si", "Do"};
const int DEMI_TONS[NB_NOTES] = {0, 2, 4, 5, 7, 9, 11, 12};  // au-dessus du do
const char* const NOMS_DUREES[3] = {"Croche", "Noire", "Blanche"};
const int DUREES[3] = {150, 300, 600};  // en ms

// La couleur de chaque note, du rouge (grave) au violet (aigu)
const Couleur COULEURS[NB_NOTES] = {
  {255, 0, 0},   {255, 120, 0}, {255, 255, 0}, {0, 255, 0},
  {0, 255, 255}, {0, 0, 255},   {120, 0, 255}, {255, 0, 255},
};

Note partition[NB_NOTES];
int nombre = 0;            // notes enregistrées
Note reglage = {0, 1};     // la note réglée par les curseurs : do, noire
bool aAfficher = true;     // quelque chose a changé : redessiner l'écran

// La fréquence d'une note, en Hz : 12 demi-tons la doublent
int frequence(int hauteur) {
  return (int)(261.63f * powf(2, DEMI_TONS[hauteur] / 12.0f));
}

void consigne(const char* quoi) {
  ecran.clear();
  ecran.title("PARTITION");
  ecran.subtitle("Bouger le curseur", quoi, STEAMI_WHITE);
  ecran.show();
}

void afficher() {
  ecran.clear();
  ecran.title("PARTITION");
  int echelle = ecran.width() > 128 ? 4 : 2;  // taille des grandes lettres
  const char* nom = NOMS[reglage.hauteur];
  int x = (ecran.width() - ecran.textWidth(nom, echelle)) / 2;
  int y = ecran.height() / 2 - ecran.textHeight(echelle);
  ecran.text(nom, x, y, STEAMI_WHITE, echelle);
  char texte[16];
  snprintf(texte, sizeof(texte), "%d/%d notes", nombre, NB_NOTES);
  ecran.subtitle(NOMS_DUREES[reglage.duree], texte, STEAMI_LIGHT);
  ecran.show();
}

// La partition sur l'anneau, la note jouée en blanc (-1 : aucune)
void montrer(int jouee) {
  for (int i = 0; i < NB_NOTES; i++) {
    if (i == jouee) {
      anneau.setPixel(i, 255, 255, 255);
    } else if (i < nombre) {
      Couleur c = COULEURS[partition[i].hauteur];
      anneau.setPixel(i, c.rouge, c.vert, c.bleu);
    } else {
      anneau.setPixel(i, 0, 0, 0);
    }
  }
  anneau.show();
}

// Règle la note et sa durée avec les deux curseurs
void lireCurseurs() {
  Note avant = reglage;
  float position = curseurNote.position();
  if (!isnan(position)) {  // NAN si le curseur est débranché
    reglage.hauteur = min(NB_NOTES - 1, (int)(position * NB_NOTES / 100));
  }
  position = curseurDuree.position();
  if (!isnan(position)) {
    reglage.duree = min(2, (int)(position * 3 / 100));
  }
  if (reglage.hauteur != avant.hauteur || reglage.duree != avant.duree) {
    aAfficher = true;
  }
}

void ajouterNote() {
  if (nombre == NB_NOTES) {
    nombre = 0;  // une neuvième note : nouvelle partition
  }
  partition[nombre] = reglage;
  nombre++;
  aAfficher = true;
  tone(SPEAKER, frequence(reglage.hauteur), DUREES[reglage.duree]);
  montrer(-1);
}

void jouerPartition() {
  for (int i = 0; i < nombre; i++) {
    int duree = DUREES[partition[i].duree];
    montrer(i);
    // Un petit silence entre les notes
    tone(SPEAKER, frequence(partition[i].hauteur), duree * 9 / 10);
    delay(duree);
  }
  montrer(-1);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  consigne("des notes");
  curseurNote.choose("Bouger le curseur des notes");
  consigne("des durées");
  curseurDuree.choose("Bouger le curseur des durées");
}

void loop() {
  lireCurseurs();
  if (aAfficher) {
    aAfficher = false;
    afficher();
  }
  if (ajouter.wasPressed()) {
    ajouterNote();
  }
  if (jouer.wasPressed()) {
    jouerPartition();
  }
  delay(30);
}
