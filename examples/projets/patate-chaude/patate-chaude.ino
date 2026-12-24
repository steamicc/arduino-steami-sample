// Petit projet : la patate chaude.
//
// Un jeu à partir de deux cartes, avec ce même croquis sur chacune. A lance la
// partie. La carte qui a la patate bipe de plus en plus vite : appuyer sur A
// pour la passer à une autre carte, prise au hasard. La passer coûte une
// seconde, et à la dernière il est trop tard. Celle qui la tient quand le temps
// est écoulé a perdu, et relance la partie avec A. Si la carte qui a la patate
// s'éteint ou s'éloigne, toutes peuvent relancer.
//
// Chaque carte annonce sans arrêt ce qu'elle sait : le numéro de la passe, la
// carte qui a la patate et les secondes qui restent, par exemple « 7:BC46:12 ».
// Une carte qui entend un numéro plus grand que le sien prend cette nouvelle,
// et la répète. Une annonce perdue n'arrête donc pas le jeu : la suivante dit
// la même chose.
//
// Pour aller plus loin : interdire de rendre la patate à celle qui vient de la
// donner.
//
// Matériel : deux cartes ou plus, toutes les révisions, avec la pile radio BLE
// HCI Layer : écran, buzzer, LED et bouton A.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiLed.h>
#include <SteamiRadio.h>

SteamiScreen ecran;
SteamiButtons boutons;
SteamiLed led;
SteamiRadio radio;

// Ce qu'annonce une carte
struct Nouvelle {
  int passe;
  char porteur[5];
  int reste;
};

String moi;  // la fin du nom de ma carte

int passe = 0;   // numéro de la dernière passe connue
String porteur = "-";  // la carte qui a la patate
int reste = 0;  // secondes ; 0 : le porteur a perdu

unsigned long derniereSeconde, dernierBip, dernierDessin;

// Les quatre derniers caractères d'un nom : « BC46 » pour « STeaMi-BC46 ».
String finDuNom(const String& nom) {
  return nom.substring(nom.length() - 4);
}

void annoncer() {
  char texte[32];
  snprintf(texte, sizeof(texte), "%d:%s:%d", passe, porteur.c_str(), reste);
  radio.advertise(radio.name(), texte);
}

// Lit l'annonce d'une carte. Faux si elle ne joue pas à la patate chaude.
bool lire(const String& carte, Nouvelle& lue) {
  String texte = radio.text(carte);
  // Un nombre, quatre caractères au plus, un nombre, séparés par « : »
  return sscanf(texte.c_str(), "%d:%4[^:]:%d", &lue.passe, lue.porteur, &lue.reste) == 3;
}

// Prend la nouvelle la plus récente des autres cartes. Faux s'il n'y en a pas.
bool ecouter() {
  bool nouvelle = false;
  String cartes[SteamiRadio::MAX_DEVICES];
  int entendues = radio.devices(cartes, SteamiRadio::MAX_DEVICES, "STeaMi-");
  for (int i = 0; i < entendues; i++) {
    Nouvelle lue;
    if (lire(cartes[i], lue) && lue.passe > passe) {
      passe = lue.passe;
      porteur = lue.porteur;
      reste = lue.reste;
      nouvelle = true;
    }
  }
  return nouvelle;
}

// Range dans noms la fin du nom de chaque carte qui joue, et rend leur nombre.
int autresJoueurs(String noms[]) {
  String cartes[SteamiRadio::MAX_DEVICES];
  int entendues = radio.devices(cartes, SteamiRadio::MAX_DEVICES, "STeaMi-");
  int nombre = 0;
  for (int i = 0; i < entendues; i++) {
    Nouvelle lue;
    if (lire(cartes[i], lue)) {
      noms[nombre] = finDuNom(cartes[i]);
      nombre++;
    }
  }
  return nombre;
}

// Vrai si j'entends encore la carte qui a la patate.
bool porteurPresent() {
  String autres[SteamiRadio::MAX_DEVICES];
  int nombre = autresJoueurs(autres);
  for (int i = 0; i < nombre; i++) {
    if (autres[i] == porteur) {
      return true;
    }
  }
  return false;
}

// Passe la patate à une autre carte, prise au hasard, s'il y en a une.
void donner(int secondes) {
  String autres[SteamiRadio::MAX_DEVICES];
  int nombre = autresJoueurs(autres);
  if (nombre == 0) {
    return;
  }
  passe++;
  porteur = autres[random(nombre)];
  reste = secondes;
  Serial.print("Patate pour ");
  Serial.print(porteur);
  Serial.print(" encore ");
  Serial.print(reste);
  Serial.println(" s");
  annoncer();
}

void dessinerAttente() {
  String autres[SteamiRadio::MAX_DEVICES];
  int nombre = autresJoueurs(autres);
  char texte[24];
  snprintf(texte, sizeof(texte), "Autres : %d", nombre);
  ecran.text("A : lancer");
  ecran.subtitle(texte);
}

void dessinerFin() {
  if (porteur == moi) {
    ecran.text("Perdu !", SteamiAt::CENTER, STEAMI_RED);
    ecran.subtitle("A : rejouer");
  } else {
    char texte[24];
    snprintf(texte, sizeof(texte), "%s a perdu", porteur.c_str());
    ecran.text(texte, SteamiAt::CENTER, STEAMI_RED);
    ecran.subtitle("");
  }
}

void dessinerPartie() {
  if (porteur == moi) {
    ecran.circle(ecran.centerX(), ecran.centerY(), ecran.radius() / 2, STEAMI_YELLOW, true);
    ecran.subtitle("A : passer !");
  } else {
    char texte[24];
    snprintf(texte, sizeof(texte), "Chez %s", porteur.c_str());
    ecran.text("Ouf...", SteamiAt::CENTER, STEAMI_GREEN);
    ecran.subtitle(texte);
  }
}

void afficher() {
  ecran.clear();
  ecran.title(moi.c_str());
  if (passe == 0) {
    dessinerAttente();
  } else if (reste == 0) {
    dessinerFin();
  } else {
    dessinerPartie();
  }
  ecran.show();
}

void perdre() {
  passe++;  // une nouvelle à répandre : j'ai perdu
  Serial.println("Perdu !");
  annoncer();
  tone(SPEAKER, 150, 1000);
  led.off();
  afficher();
}

// A passe la patate, ou lance une partie.
void appuyer(bool jeLaTiens) {
  randomSeed(micros());  // l'instant de l'appui change à chaque fois
  if (jeLaTiens) {
    if (reste > 1) {
      donner(reste - 1);
    }
  } else if (passe == 0 || porteur == moi || !porteurPresent()) {
    donner(random(15, 31));
  }
  afficher();
}

// La patate est chez moi : les secondes passent, les bips se rapprochent.
void tenir(unsigned long maintenant) {
  if (maintenant - derniereSeconde >= 1000) {
    derniereSeconde = maintenant;
    reste--;
    if (reste == 0) {
      perdre();
    }
  } else if (maintenant - dernierBip >= 100UL + 40 * reste) {
    dernierBip = maintenant;
    tone(SPEAKER, 660, 40);
    led.toggle(SteamiLed::RED);
  }
}

// Attend sans abandonner la radio.
void attendre(unsigned long duree) {
  unsigned long debut = millis();
  while (millis() - debut < duree) {
    radio.update();
    delay(5);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  radio.listen();
  moi = finDuNom(radio.name());
  afficher();
  Serial.print("Carte ");
  Serial.println(moi);
  annoncer();
  derniereSeconde = millis();
  dernierBip = derniereSeconde;
  dernierDessin = derniereSeconde;
}

void loop() {
  unsigned long maintenant = millis();
  if (ecouter()) {
    annoncer();
    derniereSeconde = maintenant;
    if (porteur == moi && reste > 0) {
      Serial.print("Reçue ! encore ");
      Serial.print(reste);
      Serial.println(" s");
    }
    afficher();
  }

  bool jeLaTiens = porteur == moi && reste > 0;
  if (boutons.wasPressed(SteamiButton::A)) {
    appuyer(jeLaTiens);
  } else if (jeLaTiens) {
    tenir(maintenant);
  } else {
    led.off();
    if (passe == 0 && maintenant - dernierDessin >= 1000) {
      dernierDessin = maintenant;
      afficher();  // le nombre de cartes entendues change
    }
  }
  attendre(20);
}
