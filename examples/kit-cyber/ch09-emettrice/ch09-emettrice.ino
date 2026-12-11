// Kit cybersécurité, chapitre 9 : carte émettrice.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 9, CC BY-NC-SA.
// Jumeau du programme MicroPython ch09-emettrice de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch09-emettrice
//
// Carte émettrice : elle n'envoie plus le mot de passe mais son empreinte, calculée par la
// fonction simpleHash : le texte part de 12345678 ; pour chaque caractère, on ajoute son code,
// on multiplie par 37 et on garde le reste de la division par 100000000. pad complète le
// résultat à 8 chiffres avec des zéros devant. Le bouton A envoie l'empreinte de `password`
// (`77323989`), le bouton B celle de `NIMPORTE QUOI` (`74364386`). La carte coffre-fort compare
// l'empreinte reçue à celle qu'elle garde. L'écran affiche le titre « Émettrice » et le nom
// radio de la carte, avec les icônes d'activité radio en haut.
//
// simpleHash et pad donnent les mêmes empreintes que simple_hash et pad du programme MicroPython
// (le calcul se fait sur 64 bits : un entier de 32 bits déborderait). simpleHash lit le texte
// octet par octet : pour du texte ASCII, comme ici, c'est la même chose que ord() de Python.
//
// Un envoi bloque la carte environ 0,6 s par trame, et jusqu'à 3 s de plus si d'autres cartes
// émettent : le croquis teste « a été appuyé » (le bouton appuyé depuis le
// dernier test), pas « est appuyé ».
//
// Se joue avec la carte coffre-fort de ce chapitre, en Arduino ou en MicroPython.
//
// Matériel : deux cartes STeaMi (coffre-fort et émettrice).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;

SteamiScreen ecran;
SteamiButtons boutons;
SteamiRadio radio;
bool pret = false;

// Complète le nombre avec des zéros devant, pour faire 8 chiffres.
String pad(uint32_t nombre) {
  String texte = String(nombre);
  while (texte.length() < 8) {
    texte = "0" + texte;
  }
  return texte;
}

// L'empreinte du message : 8 chiffres, toujours les mêmes pour le même message.
String simpleHash(const String& message) {
  uint64_t h = 12345678;
  for (unsigned int i = 0; i < message.length(); i++) {
    h = h + (uint8_t)message[i];
    h = h * 37;
    h = h % 100000000;
  }
  return pad((uint32_t)h);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image de l'écran demande beaucoup de mémoire
  boutons.begin();
  if (!radio.begin()) {
    Serial.print("Pas de radio : ");
    Serial.println(radio.error());
    return;
  }
  radio.setGroup(GROUPE);

  ecran.clear();
  ecran.title("Émettrice");
  ecran.subtitle(radio.name().c_str());
  ecran.show();
  radio.showActivity(ecran);
  pret = true;
}

void loop() {
  if (!pret) {
    return;
  }
  radio.update();
  if (boutons.wasPressed(SteamiButton::A)) {
    radio.send(simpleHash("password"));
  }
  if (boutons.wasPressed(SteamiButton::B)) {
    radio.send(simpleHash("NIMPORTE QUOI"));
  }
  delay(10);
}
