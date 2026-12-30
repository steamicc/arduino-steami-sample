// Kit cybersécurité, chapitre 15 : carte autorité de certification.
//
// D'après le livret du kit cybersécurité Vittascience, chapitre 15, CC BY-NC-SA.
// Jumeau du programme MicroPython ch15-ca de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/kit-cyber/ch15-ca
//
// Autorité de certification (CA, « Trent ») du chapitre 15. Sa paire de clés RSA est écrite en
// dur dans le programme (la clé publique l'est aussi dans le client) et le mot de passe `saucisse`
// est partagé avec le serveur honnête. À chaque requête `CVALIDER` (`SRV;n e;mot de passe`), la CA
// compare le mot de passe : s'il est bon, elle répond `SVALIDER` avec le certificat signé
// `SRV;n e;signature`, où la signature est l'identité `SRV` chiffrée avec la clé privée de la CA
// (des nombres séparés par des espaces) ; sinon (mot de passe faux ou demande mal formée) elle
// répond `validation echouee`. Seule la CA sait produire une signature qui se déchiffre avec sa
// clé publique.
//
// Le RSA est celui des blocs, à 8 bits : chaque nombre premier fait 8 bits, donc chaque caractère
// chiffré tient dans 6 octets au plus et chaque message reste sous 128 octets (mot de passe de 10
// caractères au plus).
//
// Le programme d'une carte malveillante qui prendrait la place de la CA est celui du chapitre 14 :
// `ch14-malveillante`. L'écran affiche le titre « CA » et le nom radio de la carte, avec les
// icônes d'activité radio en haut.
//
// Un envoi bloque la carte environ 0,7 s pour un message de 22 octets au plus, puis 0,6 s par
// tranche de 22 octets en plus (mesuré sur V1b et V1c), et jusqu'à 3 s de plus si d'autres cartes
// émettent.
//
// Se joue avec le serveur et le client du chapitre 15, en Arduino ou en MicroPython : mêmes noms
// de requêtes, même groupe, mêmes textes de certificat et de signature.
//
// Matériel : trois cartes STeaMi (CA, serveur et client ; la CA devient ensuite la malveillante).
// Bibliothèque STeaMi 0.75.0 ou plus récente (SteamiScreen::scroll, steamiRsa*).

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 0;
const char* const MOT_DE_PASSE = "saucisse";
// La paire de clés de la CA : la clé publique {n, e} est aussi dans le client.
const uint64_t CLE_PRIVEE[2] = {50429, 46793};

SteamiScreen ecran;
SteamiRadio radio;
bool pret = false;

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

// Le nombre de morceaux du texte coupé sur les points-virgules.
unsigned int nombreDeMorceaux(const String& texte) {
  unsigned int total = 1;
  for (unsigned int i = 0; i < texte.length(); i++) {
    if (texte[i] == ';') {
      total++;
    }
  }
  return total;
}

// Répond à une demande de validation : le certificat signé, ou `validation echouee`.
void valider(const String& demande) {
  String identite;
  String cle;
  String motDePasse;
  if (nombreDeMorceaux(demande) == 3 && morceau(demande, 0, identite) &&
      morceau(demande, 1, cle) && morceau(demande, 2, motDePasse) &&
      motDePasse == MOT_DE_PASSE) {
    String signature = steamiRsaCipher(identite, CLE_PRIVEE);
    // Une identité que la clé ne sait pas chiffrer (caractère trop grand) ne se signe pas.
    if (identite.length() == 0 || signature.length() > 0) {
      radio.sendValue("SVALIDER", identite + ";" + cle + ";" + signature);
      ecran.scroll("certificat signe : " + identite);
      return;
    }
  }
  radio.sendValue("SVALIDER", "validation echouee");
  ecran.scroll("validation echouee");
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
  ecran.title("CA");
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
    if (recu.name == "CVALIDER") {
      valider(recu.value);
    }
  }
  delay(10);
}
