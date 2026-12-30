// Kit cybersécurité, chapitre 13 : carte client, messages chiffrés.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 13, CC BY-NC-SA.
// Jumeau du programme MicroPython ch13-client de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch13-client
//
// Deuxième étape du chapitre 13 : les messages chiffrés. La carte échange d'abord les clés avec le
// serveur (requête `CLE`, comme à l'étape 1). Le bouton A envoie `MDP_SET` pour faire sauvegarder
// le mot de passe `saucisse` par le serveur, le bouton B envoie `MDP_GET` pour le récupérer. Le
// nom de la requête et son contenu sont chiffrés tous les deux avec la clé publique du serveur ;
// les réponses arrivent chiffrées avec la clé publique du client, que sa clé privée déchiffre :
// `MDP_SET` fait défiler `MDP SAUVEGARDE`, `MDP_GET` fait défiler le mot de passe. Un message qui
// ne se déchiffre pas est ignoré.
//
// Les boutons ne font rien tant que la clé du serveur n'est pas arrivée (le livret planterait
// ici). La clé reçue est relue par `steamiKeyFromText`, qui lit le texte lui-même et refuse tout
// ce qui n'est pas une clé : le livret utilise `exec` ici, la faille des chapitres 10 à 12, que ce
// portage évite.
//
// Le RSA est celui des blocs, à 8 bits : chaque nombre premier fait 8 bits, donc chaque caractère
// chiffré tient dans 6 octets au plus et chaque message reste sous 128 octets (mot de passe de 10
// caractères au plus). Un chiffre est une suite de nombres séparés par des espaces, le même texte
// que les blocs et que le programme MicroPython. L'écran affiche le titre « Client » et le nom
// radio de la carte, avec les icônes d'activité radio en haut.
//
// Un envoi bloque la carte environ 0,7 s pour un message de 22 octets au plus, puis 0,6 s par
// tranche de 22 octets en plus (mesuré sur V1b et V1c), et jusqu'à 3 s de plus si d'autres cartes
// émettent : le croquis teste « a été appuyé » (le bouton appuyé depuis le dernier test), pas
// « est appuyé ».
//
// Se joue avec le serveur du chapitre 13 (`ch13-serveur`), en Arduino ou en MicroPython :
// mêmes noms de requêtes, même groupe, mêmes textes de clé et de chiffre.
//
// Matériel : deux cartes STeaMi (client et serveur). Bibliothèque STeaMi 0.75.0 ou plus
// récente (SteamiScreen::scroll, steamiRsa*).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
const uint8_t BITS_PREMIER = 8;
const char* const MOT_DE_PASSE = "saucisse";

SteamiScreen ecran;
SteamiButtons boutons;
SteamiRadio radio;
bool pret = false;

uint64_t clePublique[2];
uint64_t clePrivee[2];
uint64_t cleServeur[2];
bool cleServeurRecue = false;

// Un nombre en texte décimal.
String nombre(uint64_t valeur) {
  return String(static_cast<unsigned long>(valeur));
}

// La clé écrite comme `str((n, e))` en MicroPython : `(n, e)`.
String cleEnTexte(const uint64_t cle[2]) {
  return "(" + nombre(cle[0]) + ", " + nombre(cle[1]) + ")";
}

// Chiffre le texte avec la clé ; faux si la bibliothèque refuse (caractère trop grand pour la clé).
bool chiffrer(const String& texte, const uint64_t cle[2], String& chiffre) {
  chiffre = steamiRsaCipher(texte, cle);
  return texte.length() == 0 || chiffre.length() > 0;
}

// Déchiffre le texte avec la clé ; faux si ce n'est pas un chiffre valide.
bool dechiffrer(const String& texte, const uint64_t cle[2], String& clair) {
  String propre = texte;
  propre.trim();
  clair = steamiRsaDecipher(propre, cle);
  return propre.length() == 0 || clair.length() > 0;
}

// Envoie une requête chiffrée : le nom et le contenu le sont avec la clé du serveur.
void envoyerChiffre(const char* nom, const char* contenu) {
  String nomChiffre;
  String contenuChiffre;
  if (chiffrer(nom, cleServeur, nomChiffre) && chiffrer(contenu, cleServeur, contenuChiffre)) {
    radio.sendValue(nomChiffre, contenuChiffre);
  }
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

  steamiRsaGenerateKeys(BITS_PREMIER, clePublique, clePrivee);
  radio.sendValue("CLE", cleEnTexte(clePublique));
}

void loop() {
  if (!pret) {
    return;
  }
  radio.update();
  if (boutons.wasPressed(SteamiButton::A) && cleServeurRecue) {
    envoyerChiffre("MDP_SET", MOT_DE_PASSE);
  }
  if (boutons.wasPressed(SteamiButton::B) && cleServeurRecue) {
    envoyerChiffre("MDP_GET", "a");
  }
  SteamiRadioMessage recu;
  while (radio.receive(recu)) {
    if (recu.name == "CLE") {
      cleServeurRecue = steamiKeyFromText(recu.value, cleServeur) || cleServeurRecue;
    } else if (recu.name.length() > 0) {
      String nomClair;
      if (!dechiffrer(recu.name, clePrivee, nomClair)) {
        continue;
      }
      if (nomClair == "MDP_SET") {
        ecran.scroll("MDP SAUVEGARDE");
      } else if (nomClair == "MDP_GET") {
        String contenu;
        if (dechiffrer(recu.value, clePrivee, contenu)) {
          ecran.scroll(contenu);
        }
      }
    }
  }
  delay(10);
}
