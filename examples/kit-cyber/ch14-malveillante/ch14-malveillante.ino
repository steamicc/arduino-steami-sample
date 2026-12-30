// Kit cybersécurité, chapitre 14 : carte malveillante.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 14, CC BY-NC-SA.
// Jumeau du programme MicroPython ch14-malveillante de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch14-malveillante
//
// Carte Mallory du chapitre 14. Elle se comporte comme le serveur du chapitre 14, avec son propre
// couple de clés, et se fait passer pour lui : au démarrage, elle envoie 10 fois son certificat
// `SRV;n e` dans des requêtes `SCERTIFICAT`, puis répond aussi à chaque `CCERTIFICAT`. Le client
// garde le premier certificat reçu. Quand c'est celui de Mallory, le mot de passe du client arrive
// chiffré avec la clé de Mallory, et `CMDP_SET` le fait défiler sur son écran. Le vrai serveur ne
// comprend plus rien.
//
// Pour que l'attaque réussisse jusqu'au bout, démarrer la carte malveillante seule, attendre
// qu'elle ait envoyé ses 10 certificats (environ 14 s, l'icône d'envoi reste visible), puis
// démarrer le client, et le vrai serveur en dernier. Si le client démarre pendant cette rafale, il
// garde bien le certificat de Mallory, mais elle n'écoute pas quand elle envoie et peut manquer la
// clé du client : elle lit alors le mot de passe sans pouvoir répondre, et le client n'affiche pas
// « MDP SAUVEGARDE ». Après la rafale, si le vrai serveur est déjà allumé, les réponses des deux
// cartes arrivent dans un ordre qui dépend du hasard.
//
// Le certificat est un texte plat, `SRV;n e` : l'identité `SRV`, un point-virgule, puis la clé
// publique (les deux nombres `n` et `e` séparés par une espace). Il se lit avec
// `steamiKeyFromText`, sans `exec`. Le livret écrit le certificat comme une liste Python relue
// avec `exec`. Une requête `CCERTIFICAT` dont le texte n'est pas une clé est ignorée.
//
// Le RSA est celui des blocs, à 8 bits : chaque nombre premier fait 8 bits, donc chaque caractère
// chiffré tient dans 6 octets au plus et chaque message reste sous 128 octets (mot de passe de 10
// caractères au plus). L'écran affiche le titre « Malveillante » et le nom radio de la carte,
// avec les icônes d'activité radio en haut.
//
// Un envoi bloque la carte environ 1,3 s par certificat (2 trames), et jusqu'à 3 s de plus si
// d'autres cartes émettent. Les 10 certificats du démarrage prennent environ 14 s si elle est seule
// (mesuré sur V1c), jusqu'à 16 s avec le serveur et le client.
//
// Se joue avec le client (`ch14-client`) et le serveur (`ch14-serveur`) du chapitre 14, en
// Arduino ou en MicroPython : mêmes noms de requêtes, même groupe, mêmes textes de clé, de
// certificat et de chiffre.
//
// Matériel : trois cartes STeaMi (client, serveur et malveillante). Bibliothèque STeaMi 0.75.0 ou
// plus récente (SteamiScreen::scroll, steamiRsa*).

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
  ecran.title("Malveillante");
  ecran.subtitle(radio.name().c_str());
  ecran.show();
  radio.showActivity(ecran);
  pret = true;

  steamiRsaGenerateKeys(BITS_PREMIER, clePublique, clePrivee);
  certificat = "SRV;" + nombre(clePublique[0]) + " " + nombre(clePublique[1]);
  for (int i = 0; i < 10; i++) {
    radio.sendValue("SCERTIFICAT", certificat);
  }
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
          ecran.scroll(contenu);
        }
      } else if (nomClair == "CMDP_GET" && mdpGarde) {
        repondreChiffre("SMDP_GET", mdpClient);
      }
    }
  }
  delay(10);
}
