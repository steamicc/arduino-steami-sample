// Petit projet : écouter du Morse.
//
// La carte écoute avec son microphone. Un son court est un point, un son long
// est un trait ; après une seconde de silence, elle écrit la lettre en grand, et
// le texte en dessous :
//   moins de 200 ms      un point
//   200 ms ou plus       un trait
//   1 seconde de silence la lettre est finie
//   3 secondes           une espace entre deux mots
// Une deuxième carte fait un bon émetteur, avec le croquis
// inovmicro/i06-code-morse : A joue un point, B un trait. Un sifflet, ou la
// voix, convient aussi.
//
// Au départ, la carte mesure pendant une seconde le bruit de la pièce : rester
// silencieux. Un son compte ensuite s'il dépasse de 10 dB (MARGE_DB) le plus
// fort de ces bruits. La LED verte s'allume quand la carte entend un son : si
// elle reste éteinte, approcher l'émetteur ; si elle s'allume toute seule,
// relancer le croquis.
//
// Le moniteur série (115200 bauds) écrit chaque signe, puis la lettre et le
// texte. Un code inconnu donne « ? » :
//   Point -> .
//   Trait -> .-
//   Lettre : A
//   Texte  : A
//
// Le microphone donne un niveau toutes les 20 ms : compter ces mesures donne la
// durée du son. Dessiner l'écran prend plusieurs dizaines de millisecondes,
// presque un point : il n'est redessiné qu'une fois la lettre finie, pour ne
// rien manquer.
//
// Dans une pièce, chaque son traîne un peu : c'est l'écho, qui changerait un
// point en trait. Un son est donc fini dès qu'il baisse de 10 dB (ECHO_DB) sous
// le plus fort de la lettre.
//
// Pour aller plus loin : ajouter les chiffres, ou répondre en Morse avec le
// buzzer.
//
// Matériel : le microphone, l'écran et la LED de la carte, sur toutes les
// révisions.
// Jumeau du programme MicroPython projets/morse-micro de micropython-steami-sample.

#include <SteamiLed.h>
#include <SteamiMicrophone.h>
#include <SteamiScreen.h>

const int FENETRE_MS = 20;  // la durée d'une mesure
const int SON_MIN_MS = 40;  // plus court, c'est un bruit parasite
const int TRAIT_MS = 200;
const int LETTRE_MS = 1000;
const int MOT_MS = 3000;
const float MARGE_DB = 10;
const float ECHO_DB = 10;
const int LETTRES_VISIBLES = 11;  // la fin du texte, qui tient en bas de l'écran rond

// Les codes des 26 lettres, de A à Z.
const char* const CODES[26] = {
  ".-", "-...", "-.-.", "-..", ".", "..-.", "--.",
  "....", "..", ".---", "-.-", ".-..", "--", "-.",
  "---", ".--.", "--.-", ".-.", "...", "-", "..-",
  "...-", ".--", "-..-", "-.--", "--..",
};

SteamiScreen ecran;
SteamiLed led;
SteamiMicrophone micro;
float seuil = 0;
String signes;  // les points et les traits de la lettre en cours
String texte;
float crete = 0;  // le niveau le plus fort de la lettre
int son = 0;      // la durée du son en cours, en ms
int silence = 0;

// Attend la mesure suivante ; renvoie le niveau sonore, en dB.
float mesurer() {
  while (!micro.levelReady()) {
    delay(1);
  }
  return micro.read();
}

void afficher(const char* message) {
  ecran.clear();
  ecran.title("Morse");
  ecran.text(message);
  ecran.show();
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

void terminerLettre() {
  char lettre[2] = {decoder(signes), '\0'};
  texte += lettre;
  ecrire("Lettre : ", lettre);
  ecrire("Texte  : ", texte);
  int debut = max(0, (int)texte.length() - LETTRES_VISIBLES);
  int debutSignes = max(0, (int)signes.length() - 8);
  ecran.clear();
  ecran.title(signes.substring(debutSignes).c_str(), STEAMI_LIGHT);
  ecran.value(lettre);
  ecran.subtitle(texte.substring(debut).c_str(), STEAMI_LIGHT);
  ecran.show();
  signes = "";
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  micro.setWindow(FENETRE_MS);
  if (!micro.begin()) {
    ecrire("Pas de microphone : ", micro.error());
    while (true) {
      delay(1000);
    }
  }
  afficher("Silence...");
  for (int i = 0; i < 1000 / FENETRE_MS; i++) {
    seuil = max(seuil, mesurer());
  }
  seuil += MARGE_DB;
  afficher("J'écoute");
  ecrire("J'écoute, seuil (dB) : ", String(lroundf(seuil)));
}

void loop() {
  float niveau = mesurer();
  if (niveau > max(seuil, crete - ECHO_DB)) {
    crete = max(crete, niveau);
    led.on(SteamiLed::GREEN);
    son += FENETRE_MS;
    silence = 0;
    return;
  }

  led.off();
  if (son >= TRAIT_MS) {
    signes += '-';
    ecrire("Trait -> ", signes);
  } else if (son >= SON_MIN_MS) {
    signes += '.';
    ecrire("Point -> ", signes);
  }
  son = 0;
  silence += FENETRE_MS;

  if (silence == LETTRE_MS) {
    crete = 0;
  }
  if (silence == LETTRE_MS && signes.length() > 0) {
    terminerLettre();
  } else if (silence == MOT_MS && texte.length() > 0) {
    texte += ' ';
  }
}
