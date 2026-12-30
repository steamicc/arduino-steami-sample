// Kit cybersécurité, chapitre 13 : carte serveur, échange de clés.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 13, CC BY-NC-SA.
// Jumeau du programme MicroPython ch13-serveur-cles de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch13-serveur-cles
//
// Première étape du chapitre 13 : l'échange des clés publiques. Au démarrage, la carte génère sa
// paire de clés RSA et attend. À chaque requête `CLE` du client, elle relit la clé publique reçue,
// répond par une requête `CLE` avec sa propre clé publique, écrite en texte `(n, e)`, et fait
// défiler la clé du client sur l'écran. Le serveur n'envoie rien au démarrage : il répond.
//
// La clé reçue est relue par `steamiKeyFromText`, qui lit le texte lui-même et refuse tout ce qui
// n'est pas une clé : le livret utilise `exec` ici, la faille des chapitres 10 à 12, que ce
// portage évite. Un texte qui n'est pas une clé est ignoré, sans réponse.
//
// Le RSA est celui des blocs, à 8 bits : chaque nombre premier fait 8 bits, donc chaque caractère
// chiffré tient dans 6 octets au plus et chaque message reste sous 128 octets (mot de passe de 10
// caractères au plus). L'écran affiche le titre « Serveur » et le nom radio de la carte, avec les
// icônes d'activité radio en haut.
//
// Un envoi bloque la carte environ 0,7 s pour un message de 22 octets au plus, puis 0,6 s par
// tranche de 22 octets en plus (mesuré sur V1b et V1c), et jusqu'à 3 s de plus si d'autres cartes
// émettent.
//
// Se joue avec le client du chapitre 13 (`ch13-client-cles`), en Arduino ou en MicroPython :
// mêmes noms de requêtes, même groupe, même texte de clé.
//
// Matériel : deux cartes STeaMi (client et serveur). Bibliothèque STeaMi 0.75.0 ou plus
// récente (SteamiScreen::scroll, steamiRsa*).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
const uint8_t BITS_PREMIER = 8;

SteamiScreen ecran;
SteamiRadio radio;
bool pret = false;

uint64_t clePublique[2];
uint64_t clePrivee[2];

// Un nombre en texte décimal.
String nombre(uint64_t valeur) {
  return String(static_cast<unsigned long>(valeur));
}

// La clé écrite comme `str((n, e))` en MicroPython : `(n, e)`.
String cleEnTexte(const uint64_t cle[2]) {
  return "(" + nombre(cle[0]) + ", " + nombre(cle[1]) + ")";
}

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
  ecran.title("Serveur");
  ecran.subtitle(radio.name().c_str());
  ecran.show();
  radio.showActivity(ecran);
  pret = true;

  steamiRsaGenerateKeys(BITS_PREMIER, clePublique, clePrivee);
}

void loop() {
  if (!pret) {
    return;
  }
  radio.update();
  SteamiRadioMessage recu;
  while (radio.receive(recu)) {
    if (recu.name == "CLE") {
      uint64_t cleClient[2];
      if (steamiKeyFromText(recu.value, cleClient)) {
        radio.sendValue("CLE", cleEnTexte(clePublique));
        ecran.scroll("cle client recue : " + cleEnTexte(cleClient));
      }
    }
  }
  delay(10);
}
