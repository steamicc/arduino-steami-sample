// Kit cybersécurité, chapitre 14 : carte client.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 14, CC BY-NC-SA.
// Jumeau du programme MicroPython ch14-client de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch14-client
//
// Client du chapitre 14, devant un serveur qui envoie un certificat. Au démarrage, la carte envoie
// sa clé publique dans la requête `CCERTIFICAT`. Le premier certificat `SCERTIFICAT` reçu est
// gardé et n'est plus remplacé : la carte en tire la clé publique du serveur, sans vérifier qui l'a
// envoyé (c'est la faille du chapitre). Le bouton A envoie `CMDP_SET` (le mot de passe
// `saucisse`), le bouton B envoie `CMDP_GET`, chiffrés avec la clé du certificat. Les réponses
// `SMDP_SET` et `SMDP_GET` sont déchiffrées avec la clé privée du client. Le certificat reçu
// s'écrit sur le moniteur série. Les requêtes portent un préfixe : `C` pour le client, `S` pour le
// serveur.
//
// Le certificat est un texte plat, `SRV;n e` : l'identité `SRV`, un point-virgule, puis la clé
// publique (les deux nombres `n` et `e` séparés par une espace). Il se découpe sur le
// point-virgule et la clé se lit avec `steamiKeyFromText`, sans `exec`. Le livret écrit le
// certificat comme une liste Python relue avec `exec`. Un certificat mal formé est ignoré.
//
// Les boutons ne font rien tant que la clé du serveur n'est pas arrivée (le livret planterait
// ici). Le RSA est celui des blocs, à 8 bits : chaque nombre premier fait 8 bits, donc chaque
// caractère chiffré tient dans 6 octets au plus et chaque message reste sous 128 octets (mot de
// passe de 10 caractères au plus). L'écran affiche le titre « Client » et le nom radio de la
// carte, avec les icônes d'activité radio en haut.
//
// Un envoi bloque la carte environ 0,7 s pour un message de 22 octets au plus, puis 0,6 s par
// tranche de 22 octets en plus (mesuré sur V1b et V1c), et jusqu'à 3 s de plus si d'autres cartes
// émettent : le croquis teste « a été appuyé » (le bouton appuyé depuis le dernier test), pas
// « est appuyé ».
//
// Se joue avec le serveur (`ch14-serveur`) et la carte malveillante (`ch14-malveillante`) du
// chapitre 14, en Arduino ou en MicroPython : mêmes noms de requêtes, même groupe, mêmes textes
// de clé, de certificat et de chiffre.
//
// Matériel : trois cartes STeaMi (client, serveur et malveillante). Bibliothèque STeaMi 0.75.0 ou
// plus récente (SteamiScreen::scroll, steamiRsa*).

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
bool certificatGarde = false;

// Un nombre en texte décimal.
String nombre(uint64_t valeur) {
  return String(static_cast<unsigned long>(valeur));
}

// La clé écrite comme `str((n, e))` en MicroPython : `(n, e)`.
String cleEnTexte(const uint64_t cle[2]) {
  return "(" + nombre(cle[0]) + ", " + nombre(cle[1]) + ")";
}

// Le morceau numéro `index` du texte coupé sur les points-virgules, comme `texte.split(';')`.
// Faux s'il n'y a pas autant de morceaux.
bool morceau(const String& texte, unsigned int index, String& resultat) {
  int debut = 0;
  for (unsigned int i = 0; i < index; i++) {
    int fin = texte.indexOf(';', debut);
    if (fin < 0) {
      return false;
    }
    debut = fin + 1;
  }
  int fin = texte.indexOf(';', debut);
  resultat = fin < 0 ? texte.substring(debut) : texte.substring(debut, fin);
  return true;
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

// Envoie une requête chiffrée : le nom et le contenu le sont avec la clé du certificat.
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
  radio.sendValue("CCERTIFICAT", cleEnTexte(clePublique));
}

void loop() {
  if (!pret) {
    return;
  }
  radio.update();
  if (boutons.wasPressed(SteamiButton::A) && certificatGarde) {
    envoyerChiffre("CMDP_SET", MOT_DE_PASSE);
  }
  if (boutons.wasPressed(SteamiButton::B) && certificatGarde) {
    envoyerChiffre("CMDP_GET", "a");
  }
  SteamiRadioMessage recu;
  while (radio.receive(recu)) {
    if (recu.name == "SCERTIFICAT") {
      // Le premier certificat reçu est gardé, les suivants sont ignorés.
      String texteCle;
      if (!certificatGarde && morceau(recu.value, 1, texteCle) &&
          steamiKeyFromText(texteCle, cleServeur)) {
        certificatGarde = true;
        Serial.print("certificat recu : ");
        Serial.println(recu.value);
      }
    } else if (recu.name.length() > 0) {
      String nomClair;
      if (!dechiffrer(recu.name, clePrivee, nomClair)) {
        continue;
      }
      if (nomClair == "SMDP_SET") {
        ecran.scroll("MDP SAUVEGARDE");
      } else if (nomClair == "SMDP_GET") {
        String contenu;
        if (dechiffrer(recu.value, clePrivee, contenu)) {
          ecran.scroll(contenu);
        }
      }
    }
  }
  delay(10);
}
