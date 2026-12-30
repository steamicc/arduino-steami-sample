// Kit cybersécurité, chapitre 13 : carte serveur, messages chiffrés.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 13, CC BY-NC-SA.
// Jumeau du programme MicroPython ch13-serveur de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch13-serveur
//
// Deuxième étape du chapitre 13 : les messages chiffrés. À la requête `CLE` du client, le serveur
// relit la clé reçue et répond avec sa clé publique. Les autres messages sont déchiffrés avec la
// clé privée du serveur : `MDP_SET` fait garder le mot de passe reçu (et répond `MDP_SET`),
// `MDP_GET` renvoie le mot de passe gardé dans une requête `MDP_GET`. Les réponses sont chiffrées
// avec la clé publique du client. Le moniteur série montre le texte chiffré (une suite de nombres)
// puis le clair après déchiffrement. Avant tout `MDP_SET`, `MDP_GET` ne renvoie rien. Un message
// qui ne se déchiffre pas est ignoré.
//
// La clé reçue est relue par `steamiKeyFromText`, qui lit le texte lui-même et refuse tout ce qui
// n'est pas une clé : le livret utilise `exec` ici, la faille des chapitres 10 à 12, que ce
// portage évite.
//
// Le RSA est celui des blocs, à 8 bits : chaque nombre premier fait 8 bits, donc chaque caractère
// chiffré tient dans 6 octets au plus et chaque message reste sous 128 octets (mot de passe de 10
// caractères au plus). Un chiffre est une suite de nombres séparés par des espaces, le même texte
// que les blocs et que le programme MicroPython. L'écran affiche le titre « Serveur » et le nom
// radio de la carte, avec les icônes d'activité radio en haut.
//
// Un envoi bloque la carte environ 0,7 s pour un message de 22 octets au plus, puis 0,6 s par
// tranche de 22 octets en plus (mesuré sur V1b et V1c), et jusqu'à 3 s de plus si d'autres cartes
// émettent.
//
// Se joue avec le client du chapitre 13 (`ch13-client`), en Arduino ou en MicroPython :
// mêmes noms de requêtes, même groupe, mêmes textes de clé et de chiffre.
//
// Matériel : deux cartes STeaMi (client et serveur). Bibliothèque STeaMi 0.75.0 ou plus
// récente (steamiRsa*).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
const uint8_t BITS_PREMIER = 8;

SteamiScreen ecran;
SteamiRadio radio;
bool pret = false;

uint64_t clePublique[2];
uint64_t clePrivee[2];
uint64_t cleClient[2];
bool cleClientRecue = false;
String mdpClient;
bool mdpGarde = false;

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

// Répond au client : le nom et le contenu sont chiffrés avec la clé du client. Sans clé du client,
// il n'y a rien à envoyer.
void repondreChiffre(const char* nom, const String& contenu) {
  String nomChiffre;
  String contenuChiffre;
  if (cleClientRecue && chiffrer(nom, cleClient, nomChiffre) &&
      chiffrer(contenu, cleClient, contenuChiffre)) {
    radio.sendValue(nomChiffre, contenuChiffre);
  }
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
      if (steamiKeyFromText(recu.value, cleClient)) {
        cleClientRecue = true;
        radio.sendValue("CLE", cleEnTexte(clePublique));
      }
    } else if (recu.name.length() > 0) {
      Serial.print("chiffre : ");
      Serial.println(recu.name);
      String nomClair;
      if (!dechiffrer(recu.name, clePrivee, nomClair)) {
        continue;
      }
      Serial.print("clair : ");
      Serial.println(nomClair);
      if (nomClair == "MDP_SET") {
        String contenu;
        if (dechiffrer(recu.value, clePrivee, contenu)) {
          mdpClient = contenu;
          mdpGarde = true;
          repondreChiffre("MDP_SET", "a");
        }
      } else if (nomClair == "MDP_GET" && mdpGarde) {
        repondreChiffre("MDP_GET", mdpClient);
      }
    }
  }
  delay(10);
}
