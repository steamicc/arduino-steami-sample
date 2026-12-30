// Kit cybersécurité, chapitre 15 : carte serveur.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 15, CC BY-NC-SA.
// Jumeau du programme MicroPython ch15-serveur de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch15-serveur
//
// Serveur du chapitre 15. Au démarrage, il envoie à la CA sa demande `CVALIDER` : son certificat
// `SRV;n e` suivi du mot de passe `saucisse` partagé avec la CA (`SRV;n e;saucisse`). Quand la CA
// répond `SVALIDER`, le serveur remplace son certificat par le certificat signé
// `SRV;n e;signature` et n'envoie plus que celui-ci aux clients (`SCERTIFICAT`, en réponse à
// `CCERTIFICAT`). Si la CA répond `validation echouee`, il garde son certificat sans signature.
// Le reste est le serveur du chapitre 14. Lancer d'abord la CA, puis le serveur, puis le client.
//
// Le certificat est un texte plat : `SRV;n e` avant la validation, `SRV;n e;signature` après
// (l'identité `SRV`, la clé publique en deux nombres séparés par une espace, puis la signature de
// la CA). La clé du client se lit avec `steamiKeyFromText`, sans `exec` : le livret écrit le
// certificat comme une liste Python relue avec `exec`. Une requête `CCERTIFICAT` dont le texte
// n'est pas une clé est ignorée.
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
// Se joue avec la CA et le client du chapitre 15, en Arduino ou en MicroPython : mêmes noms de
// requêtes, même groupe, mêmes textes de clé, de certificat et de chiffre.
//
// Matériel : trois cartes STeaMi (CA, serveur et client). Bibliothèque STeaMi 0.75.0 ou plus
// récente (steamiRsa*).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
const uint8_t BITS_PREMIER = 8;
const char* const MOT_DE_PASSE_CA = "saucisse";

SteamiScreen ecran;
SteamiRadio radio;
bool pret = false;

uint64_t clePublique[2];
uint64_t clePrivee[2];
uint64_t cleClient[2];
bool cleClientRecue = false;
String certificat;
String mdpClient;
bool mdpGarde = false;

// Un nombre en texte décimal.
String nombre(uint64_t valeur) {
  return String(static_cast<unsigned long>(valeur));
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
  certificat = "SRV;" + nombre(clePublique[0]) + " " + nombre(clePublique[1]);
  radio.sendValue("CVALIDER", certificat + ";" + MOT_DE_PASSE_CA);
}

void loop() {
  if (!pret) {
    return;
  }
  radio.update();
  SteamiRadioMessage recu;
  while (radio.receive(recu)) {
    if (recu.name == "CCERTIFICAT") {
      if (steamiKeyFromText(recu.value, cleClient)) {
        cleClientRecue = true;
        radio.sendValue("SCERTIFICAT", certificat);
      }
    } else if (recu.name == "SVALIDER") {
      if (recu.value != "validation echouee") {
        certificat = recu.value;
      }
    } else if (recu.name.length() > 0) {
      String nomClair;
      if (!dechiffrer(recu.name, clePrivee, nomClair)) {
        continue;
      }
      if (nomClair == "CMDP_SET") {
        String contenu;
        if (dechiffrer(recu.value, clePrivee, contenu)) {
          mdpClient = contenu;
          mdpGarde = true;
          repondreChiffre("SMDP_SET", "a");
        }
      } else if (nomClair == "CMDP_GET" && mdpGarde) {
        repondreChiffre("SMDP_GET", mdpClient);
      }
    }
  }
  delay(10);
}
