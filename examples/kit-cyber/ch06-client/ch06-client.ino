// Kit cybersécurité, chapitre 6 : carte client.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 6, CC BY-NC-SA.
// Jumeau du programme MicroPython ch06-client de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch06-client
//
// Carte client avec chiffrement de César. Même croquis qu'au chapitre 4, mais le nom et la
// valeur de chaque message sont chiffrés avec le bloc de César (décalage de 3) à l'envoi, et
// déchiffrés à la réception : le client affiche toujours le bon solde, alors que la carte
// malveillante ne voit que des textes chiffrés. Le serveur doit utiliser le même décalage. Le
// chiffre de César ne change que les lettres : les soldes sont écrits en lettres, pas en
// chiffres. L'écran affiche le titre « Client » et le nom radio de la carte, avec les icônes
// d'activité radio en haut.
//
// steamiCaesar() de la bibliothèque STeaMi donne le même texte que le bloc de César et que
// l'aide du programme MicroPython : une carte Arduino et une carte MicroPython se comprennent.
//
// Un envoi bloque la carte environ 0,7 s pour un message de 22 octets au plus, puis 0,6 s par
// tranche de 22 octets en plus (mesuré sur V1b et V1c), et jusqu'à 3 s de plus si d'autres cartes
// émettent : le croquis teste « a été appuyé » (le bouton appuyé depuis le dernier test), pas
// « est appuyé ».
//
// Matériel : trois cartes STeaMi (client, serveur et malveillante). Bibliothèque STeaMi 0.75.0
// ou plus récente (SteamiScreen::scroll).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
const int DECALAGE = 3;
const char* const IDENTIFIANT = "abcdef";

SteamiScreen ecran;
SteamiButtons boutons;
SteamiRadio radio;
bool pret = false;

String chiffrer(const String& texte) {
  return steamiCaesar(texte, DECALAGE, true);
}

String dechiffrer(const String& texte) {
  return steamiCaesar(texte, DECALAGE, false);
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
  ecran.title("Client");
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
    radio.sendValue(chiffrer("demande_solde"), chiffrer(IDENTIFIANT));
  }
  SteamiRadioMessage recu;
  while (radio.receive(recu)) {
    if (recu.name.length() > 0 && dechiffrer(recu.name) == "reponse_solde") {
      ecran.scroll(dechiffrer(recu.value));
    }
  }
  delay(10);
}
