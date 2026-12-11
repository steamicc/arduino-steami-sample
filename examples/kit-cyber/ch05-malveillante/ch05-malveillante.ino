// Kit cybersécurité, chapitre 5 : carte malveillante.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 5, CC BY-NC-SA.
// Jumeau du programme MicroPython ch05-malveillante de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch05-malveillante
//
// Carte malveillante : elle écoute sans rien envoyer. Tous les messages entendus s'écrivent sur
// le moniteur série (la console, 115200 bauds : nom et valeur), même chiffrés. La carte retient
// l'identifiant de la dernière `demande_solde` ; quand la `reponse_solde` arrive, elle compose
// « identifiant : solde », l'écrit sur le moniteur série et le fait défiler sur l'écran. L'écran
// affiche le titre « Malveillante » et le nom radio de la carte, avec les icônes d'activité
// radio en haut.
//
// Elle se joue avec le client et le serveur du chapitre 4, et reste la même au chapitre 6 : le
// moniteur série y montre alors des textes chiffrés et rien ne défile.
//
// Matériel : trois cartes STeaMi (client, serveur et malveillante). Bibliothèque STeaMi 0.75.0
// ou plus récente (SteamiScreen::scroll).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;

SteamiScreen ecran;
SteamiRadio radio;
String identifiant;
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
  ecran.title("Malveillante");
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
  SteamiRadioMessage recu;
  while (radio.receive(recu)) {
    if (recu.name.length() > 0) {
      Serial.println(recu.name + " : " + recu.value);
    }
    if (recu.name == "demande_solde") {
      identifiant = recu.value;
    } else if (recu.name == "reponse_solde") {
      String texte = identifiant + " : " + recu.value;
      Serial.println(texte);
      ecran.scroll(texte);
    }
  }
  delay(10);
}
