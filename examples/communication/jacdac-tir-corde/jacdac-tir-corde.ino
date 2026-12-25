// Tir à la corde Jacdac. Deux joueurs tirent sur une corde de lumière. Le joueur
// rouge tape sur le bouton carré, le joueur bleu appuie sur le bouton rotatif.
// La bande est rouge d'un côté, bleue de l'autre, avec un nœud blanc entre les
// deux : chaque appui pousse le nœud d'une LED vers l'adversaire. Le premier
// qui remplit toute la bande de sa couleur gagne. Un appui relance une partie.
//
// Matériel : les modules Keycap Button et Rotary Button du kit Jacdac A de
// KittenBot, et le module RGB Strip du kit B avec une bande de LED. Le joueur
// rouge se place au début de la bande, du côté du module. Régler LONGUEUR sur
// le nombre de LED de la bande.
//
// Alimentation : brancher aussi le module Power du kit B, avec son chargeur.
// Le connecteur de la carte ne fournit pas assez de courant pour une bande de LED.
//
// Pas encore essayé avec les vrais modules.

#include <SteamiScreen.h>
#include <SteamiJacdac.h>

SteamiScreen ecran;

const int LONGUEUR = 30;  // LED de la bande, 75 au plus

JacdacKeycapButton rouge;
JacdacRotaryButton bleu;
JacdacRgbStrip bande(0, LONGUEUR);

const int NB_NOTES = 4;
const int VICTOIRE[NB_NOTES] = {784, 988, 1175, 1568};  // sol, si, ré, sol

// Rouge avant le nœud, bleu après
void tracer(int noeud) {
  for (int i = 0; i < LONGUEUR; i++) {
    if (i < noeud) {
      bande.setPixel(i, 255, 0, 0);
    } else if (i > noeud) {
      bande.setPixel(i, 0, 0, 255);
    } else {
      bande.setPixel(i, 255, 255, 255);
    }
  }
  bande.show();
}

void afficher(const char* message, SteamiRgb couleur, const char* conseil) {
  ecran.clear();
  ecran.title("LA CORDE");
  ecran.text(message, SteamiAt::CENTER, couleur, 2);
  ecran.subtitle(conseil, STEAMI_LIGHT);
  ecran.show();
}

// Une partie : rend la place du nœud à la fin.
int jouer() {
  const int depart = LONGUEUR / 2;
  int noeud = depart;
  tracer(noeud);
  for (int reste = 3; reste > 0; reste--) {
    char chiffre[12];
    snprintf(chiffre, sizeof(chiffre), "%d", reste);
    afficher(chiffre, STEAMI_LIGHT, "Rouge contre bleu");
    tone(SPEAKER, 440, 100);
    delay(900);
  }
  rouge.getPresses();  // les appuis d'avant le départ ne comptent pas
  bleu.getPresses();
  afficher("TIREZ !", STEAMI_LIGHT, "Rouge contre bleu");
  tone(SPEAKER, 880, 300);
  // La même avance à prendre des deux côtés, que LONGUEUR soit paire ou impaire
  while (abs(noeud - depart) < LONGUEUR - depart) {
    int avance = rouge.getPresses();
    avance -= bleu.getPresses();
    if (avance != 0) {
      noeud += avance;
      tracer(noeud);
    }
    delay(20);
  }
  return noeud;
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
}

// Une partie
void loop() {
  if (jouer() >= LONGUEUR) {
    bande.fill(255, 0, 0);
    afficher("ROUGE", STEAMI_RED, "Appuyer : rejouer");
  } else {
    bande.fill(0, 0, 255);
    afficher("BLEU", STEAMI_BLUE, "Appuyer : rejouer");
  }
  for (int i = 0; i < NB_NOTES; i++) {
    tone(SPEAKER, VICTOIRE[i], 120);
    delay(130);
  }
  delay(1000);  // le temps d'arrêter de taper
  rouge.getPresses();
  bleu.getPresses();
  while (rouge.getPresses() + bleu.getPresses() == 0) {
    delay(50);
  }
}
