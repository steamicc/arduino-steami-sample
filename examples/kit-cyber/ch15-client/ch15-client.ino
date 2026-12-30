// Kit cybersécurité, chapitre 15 : carte client.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 15, CC BY-NC-SA.
// Jumeau du programme MicroPython ch15-client de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch15-client
//
// Client du chapitre 15, qui vérifie le certificat. La clé publique de la CA est écrite en dur. Le
// premier certificat `SCERTIFICAT` reçu qui est valide est gardé : la carte le découpe, déchiffre
// sa signature (le dernier champ) avec la clé de la CA et ne l'accepte que si le résultat est
// `SRV`. Un certificat sans signature, ou dont la signature ne se déchiffre pas en `SRV`, comme
// celui de la carte malveillante, est refusé : la raison s'écrit sur le moniteur série, l'écran
// montre seulement « Refuse » (sans défiler : un défilement long ferait manquer le bon
// certificat) et la carte attend le bon. Un certificat mal formé est refusé de même. Le reste est
// le client du chapitre 14 (boutons A et B, `CMDP_SET` et `CMDP_GET`).
//
// Même pendant que la carte malveillante envoie ses 10 certificats, celui du vrai serveur arrive
// en général 3 à 7 s après le démarrage du client. Le client ne demande le certificat qu'une fois,
// au démarrage : si cette demande se perd dans la rafale, appuyer sur RESET pour la renvoyer.
//
// Le certificat est un texte plat : `SRV;n e` avant la validation, `SRV;n e;signature` après
// (l'identité `SRV`, la clé publique en deux nombres séparés par une espace, puis la signature de
// la CA). Il se découpe sur le point-virgule et la clé se lit avec `steamiKeyFromText`, sans
// `exec` : le livret écrit le certificat comme une liste Python relue avec `exec`.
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
// Se joue avec la CA et le serveur du chapitre 15, en Arduino ou en MicroPython : mêmes noms de
// requêtes, même groupe, mêmes textes de clé, de certificat et de chiffre.
//
// Matériel : trois cartes STeaMi (CA, serveur et client ; la CA devient ensuite la malveillante).
// Bibliothèque STeaMi 0.75.0 ou plus récente (SteamiScreen::scroll, steamiRsa*).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
const uint8_t BITS_PREMIER = 8;
const char* const MOT_DE_PASSE = "saucisse";
// La clé publique {n, e} de la CA.
const uint64_t CLE_CA[2] = {50429, 65537};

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

// Efface l'écran sauf la bande du haut (un dixième de la hauteur), où la radio dessine ses icônes :
// ecran.clear() effacerait aussi l'icône de réception.
void effacerSousIcones() {
  int bande = ecran.height() / 10;
  ecran.rect(0, bande, ecran.width(), ecran.height() - bande, STEAMI_BLACK, true);
}

// Le certificat est gardé seulement si sa clé se lit et si sa signature se déchiffre en `SRV` avec
// la clé de la CA. Sinon la raison va sur le moniteur série et l'écran montre « Refuse » sans
// bloquer.
void verifierCertificat(const String& certificat) {
  String texteCle;
  String signature;
  String identite;
  uint64_t cleLue[2] = {0, 0};
  if (morceau(certificat, 1, texteCle) && steamiKeyFromText(texteCle, cleLue) &&
      morceau(certificat, 2, signature)) {
    dechiffrer(signature, CLE_CA, identite);
  }
  if (identite == "SRV") {
    certificatGarde = true;
    cleServeur[0] = cleLue[0];
    cleServeur[1] = cleLue[1];
    Serial.print("certificat valide : ");
    Serial.println(certificat);
    ecran.scroll("certificat serveur valide");
  } else {
    Serial.print("certificat refuse : ");
    Serial.println(certificat);
    effacerSousIcones();
    ecran.title("Refuse");
    ecran.show();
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
      if (!certificatGarde) {
        verifierCertificat(recu.value);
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
