// Kit cybersécurité, chapitre 8 : carte attaquante.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 8, CC BY-NC-SA.
// Jumeau du programme MicroPython ch08-attaquante de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch08-attaquante
//
// Carte attaquante : attaque par dictionnaire. Au démarrage, elle envoie par radio, l'un après
// l'autre, les 50 mots de passe courants du dictionnaire du livret (de `123456` à `1q2w3e4r`),
// avec une pause de 50 ms entre deux envois. La carte coffre-fort du chapitre 7 s'ouvre dès
// qu'un mot est le bon (`password`, le huitième) : environ 6 s après le début de l'attaque, sans
// attendre la fin de l'envoi. L'écran affiche le titre « Attaquante » et le nom radio de la carte,
// avec les icônes d'activité radio en haut, puis « terminé » après le dernier mot.
//
// Durée : un envoi bloque la carte environ 0,7 s pour un mot court (une trame radio), et
// jusqu'à 3 s de plus si d'autres cartes émettent. Sans autre émetteur, l'attaque des 50 mots dure
// environ 39 s (mesuré sur V1c), bien plus que sur micro:bit où elle prenait quelques secondes. Le
// dictionnaire est gardé en entier, comme dans le livret : pour un essai plus court, retirer des
// mots de la liste, ou mettre le bon mot de passe en tête.
//
// Se joue avec la carte coffre-fort du chapitre 7, en Arduino ou en MicroPython.
//
// Matériel : deux cartes STeaMi (coffre-fort du chapitre 7 et attaquante).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
const uint16_t PAUSE_MS = 50;
const char* const DICTIONNAIRE[] = {
    "123456", "123456789", "12345", "000000", "azerty", "qwerty", "motdepasse",
    "password", "bonjour", "soleil", "doudou", "chocolat", "camille", "julien",
    "football", "rugby", "marseille", "paris", "toulouse", "starwars", "dragon",
    "love", "iloveyou", "bienvenue", "maison", "ordinateur", "toto", "titi",
    "tata", "abc123", "123abc", "papa", "maman", "bebe", "chien", "chat", "lapin",
    "voiture", "voiture123", "argent", "argent123", "argent2024", "soleil123",
    "coucou", "coucou123", "password1", "motdepasse1", "azerty123", "azertyuiop",
    "1q2w3e4r"};
const int NB_MOTS = sizeof(DICTIONNAIRE) / sizeof(DICTIONNAIRE[0]);

SteamiScreen ecran;
SteamiRadio radio;
bool pret = false;

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image de l'écran demande beaucoup de mémoire
  if (!radio.begin()) {
    Serial.print("Pas de radio : ");
    Serial.println(radio.error());
    return;
  }
  radio.setGroup(GROUPE);

  ecran.clear();
  ecran.title("Attaquante");
  ecran.subtitle(radio.name().c_str());
  ecran.show();
  radio.showActivity(ecran);

  for (int i = 0; i < NB_MOTS; i++) {
    radio.send(DICTIONNAIRE[i]);
    delay(PAUSE_MS);
  }

  ecran.text("terminé");
  ecran.show();
  pret = true;
}

void loop() {
  if (!pret) {
    return;
  }
  radio.update();
  delay(10);
}
