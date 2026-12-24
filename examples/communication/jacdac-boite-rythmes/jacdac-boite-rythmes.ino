// Boîte à rythmes Jacdac : les 8 LED de l'anneau sont les 8 pas d'un rythme qui
// tourne en boucle. La LED blanche avance d'un pas à la fois : quand elle passe
// sur un pas allumé, le buzzer frappe ; sur un pas éteint, c'est un silence.
// L'écran montre la grille des 8 pas et le tempo.
//
// Pour composer un rythme :
// 1. écouter : les pas allumés sont bleus, sur l'anneau et à l'écran ;
// 2. tourner le bouton rotatif pour choisir un pas : sa LED est orange s'il est
//    éteint, violette s'il est allumé, et l'écran l'entoure en jaune ;
// 3. appuyer sur le bouton carré pour allumer ou éteindre ce pas ;
// 4. recommencer avec les autres pas, et bouger le curseur pour régler le
//    tempo, de 60 à 240 battements par minute.
//
// Matériel : les modules RGB Ring, Rotary Button, Keycap Button et Slider du
// kit Jacdac A de KittenBot, branchés sur le connecteur Jacdac de la carte.
// Sans curseur, le tempo reste à 120.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;
JacdacRgbRing anneau;
JacdacRotaryButton molette;
JacdacKeycapButton bouton;
JacdacSlider curseur;

const int NB_PAS = 8;  // LED de l'anneau du kit A : un pas par LED
// Dessiner l'écran est lent et retarde le rythme : pas plus souvent
const unsigned long REDESSIN_MS = 300;

// Les pas allumés : un premier rythme
bool pas[NB_PAS] = {true, false, false, false, true, false, true, false};
int choisi = 0;   // le pas choisi avec le bouton rotatif
int tete = 0;     // le pas en train de jouer
int tempo = 120;  // en battements par minute

unsigned long debutPas = 0;  // quand le pas a commencé
unsigned long dureePas = 0;  // le premier pas part tout de suite

bool anneauChange = true;  // l'anneau ne montre plus le bon rythme

// Ce que montre l'écran
bool dejaAffiche = false;
bool pasAffiches[NB_PAS];
int choisiAffiche = 0;
int tempoAffiche = 0;
unsigned long dessine = 0;  // quand l'écran a été dessiné

// La grille des pas et le tempo, à l'écran
void afficher() {
  int cote = ecran.width() / 12;  // côté d'une case
  int x0 = (ecran.width() - NB_PAS * (cote + 2)) / 2;
  int y = (ecran.height() - cote) / 2;
  ecran.clear();
  ecran.title("RYTHME");
  for (int i = 0; i < NB_PAS; i++) {
    int x = x0 + i * (cote + 2);
    ecran.rect(x, y, cote, cote, pas[i] ? STEAMI_BLUE : STEAMI_DARK, true);
    if (i == choisi) {
      ecran.rect(x - 2, y - 2, cote + 4, cote + 4, STEAMI_YELLOW);
    }
  }
  char texte[24];
  snprintf(texte, sizeof(texte), "%d battements/min", tempo);
  ecran.subtitle(texte, STEAMI_LIGHT);
  ecran.show();
}

// Le rythme sur l'anneau
void dessinerAnneau() {
  for (int i = 0; i < NB_PAS; i++) {
    if (i == tete) {
      anneau.setPixel(i, 255, 255, 255);  // blanc
    } else if (i == choisi && pas[i]) {
      anneau.setPixel(i, 200, 0, 255);  // violet
    } else if (i == choisi) {
      anneau.setPixel(i, 255, 100, 0);  // orange
    } else if (pas[i]) {
      anneau.setPixel(i, 0, 0, 255);  // bleu
    } else {
      anneau.setPixel(i, 0, 0, 0);  // éteint
    }
  }
  anneau.show();
}

// Vrai si l'écran ne montre plus le bon rythme ou le bon tempo
bool ecranChange() {
  for (int i = 0; i < NB_PAS; i++) {
    if (pas[i] != pasAffiches[i]) {
      return true;
    }
  }
  // Le curseur tremble un peu : le tempo compte s'il change de tranche de 5.
  return choisi != choisiAffiche || tempo / 5 != tempoAffiche / 5;
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  debutPas = millis();
}

void loop() {
  float crans = molette.position();
  if (!isnan(crans)) {  // NAN si le bouton rotatif est débranché
    // Une position négative donne un reste négatif : + NB_PAS le rend positif.
    int nouveau = ((int)crans % NB_PAS + NB_PAS) % NB_PAS;
    if (nouveau != choisi) {
      choisi = nouveau;
      anneauChange = true;
    }
  }
  if (bouton.wasPressed()) {
    pas[choisi] = !pas[choisi];
    anneauChange = true;
  }
  float position = curseur.position();
  if (!isnan(position)) {
    tempo = 60 + (int)(position * 1.8f);
  }

  if (millis() - debutPas >= dureePas) {  // temps du pas suivant
    tete = (tete + 1) % NB_PAS;
    debutPas += dureePas;  // l'heure prévue : un retard ne décale pas la suite
    dureePas = 60000 / tempo / 2;  // deux pas par battement
    if (millis() - debutPas >= dureePas) {  // plus d'un pas de retard
      debutPas = millis();                  // repartir de maintenant
    }
    if (pas[tete]) {
      // Un son grave sur les temps forts
      tone(SPEAKER, tete % 4 == 0 ? 150 : 400, 40);
    }
    dessinerAnneau();
  }
  if (anneauChange) {  // l'anneau répond tout de suite
    anneauChange = false;
    dessinerAnneau();
  }

  if (!dejaAffiche || (ecranChange() && millis() - dessine >= REDESSIN_MS)) {
    dejaAffiche = true;
    for (int i = 0; i < NB_PAS; i++) {
      pasAffiches[i] = pas[i];
    }
    choisiAffiche = choisi;
    tempoAffiche = tempo;
    afficher();
    dessine = millis();
  }
  delay(5);
}
