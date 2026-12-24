// Petit projet : pierre, feuille, ciseaux.
//
// Se joue contre la carte, ou à deux avec deux cartes et ce même croquis.
// Choisir avec la croix : gauche pour pierre, haut pour feuille, droite pour
// ciseaux. MENU passe d'un mode à l'autre.
//
// À deux, chaque carte annonce par radio la manche et son choix, sans arrêt :
// une annonce perdue est donc remplacée par la suivante. Le résultat s'affiche
// quand les deux cartes ont choisi pour la même manche. Pendant l'attente de
// l'autre carte, MENU abandonne le choix. L'adversaire est la carte la plus
// proche au premier choix, jusqu'au prochain changement de mode.
//
// Les choix sont numérotés 0, 1, 2 dans l'ordre pierre, feuille, ciseaux :
// chacun bat le précédent. Le reste de (moi - autre) divisé par 3 dit donc
// tout : 0 pour une égalité, 1 si je gagne, 2 si je perds.
//
// Pour aller plus loin : arrêter la partie à 5 points, ou jouer un son selon le
// résultat.
//
// Matériel : la croix, le bouton MENU et l'écran de la carte, sur toutes les
// révisions. À deux : deux cartes, avec la pile radio BLE HCI Layer.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiRadio.h>

const char* NOMS[3] = {"Pierre", "Feuille", "Ciseaux"};
const SteamiButton TOUCHES[3] = {SteamiButton::LEFT, SteamiButton::UP, SteamiButton::RIGHT};
const char* RESULTATS[3] = {"Égalité", "Gagné !", "Perdu"};
const SteamiRgb COULEURS[3] = {STEAMI_YELLOW, STEAMI_GREEN, STEAMI_RED};
const int AUCUN = -1;      // pas de choix
const int PAS_CHOISI = 3;  // annoncé avant de choisir

SteamiScreen ecran;
SteamiButtons boutons;
SteamiRadio radio;

struct Annonce {
  int manche, choix;
};

bool aDeux = false;
String adversaire;  // le nom de l'autre carte, vide avant le premier choix
int manche = 1;
int mesPoints = 0;
int sesPoints = 0;

void ecrirePoints() {
  char texte[28];
  snprintf(texte, sizeof(texte), "%d - %d", mesPoints, sesPoints);
  ecran.subtitle(texte);
}

void afficher(const char* titre, const char* texte, SteamiRgb couleur) {
  ecran.clear();
  ecran.title(titre);
  ecran.text(texte, SteamiAt::CENTER, couleur, 2);
  ecrirePoints();
  ecran.show();
}

void inviter() {
  ecran.clear();
  // Sur l'écran de 128 pixels, des textes plus courts
  bool grand = ecran.width() > 200;
  const char* titreSeul = grand ? "Contre la carte" : "Seul";
  ecran.title(aDeux ? "À deux" : titreSeul);
  int largeur = ecran.textWidth("^ Feuille");
  int x = ecran.centerX() - largeur / 2;
  int y = ecran.centerY() - ecran.height() / 6;
  ecran.text("^ Feuille", x, y);
  ecran.text(grand ? "< Pierre" : "Pierre", SteamiAt::W);
  ecran.text(grand ? "Ciseaux >" : "Ciseaux", SteamiAt::E);
  ecrirePoints();
  ecran.show();
}

// Attend sans abandonner la radio.
void attendre(unsigned long duree) {
  unsigned long debut = millis();
  while (millis() - debut < duree) {
    radio.update();
    delay(5);
  }
}

// La manche et le choix de l'autre carte ; manche 0 si elle n'annonce rien.
Annonce lireAutre() {
  String cartes[1];
  if (adversaire == "" && radio.devices(cartes, 1, "STeaMi-") > 0) {
    adversaire = cartes[0];  // la plus proche
  }
  if (!radio.hasValue(adversaire)) {
    return {0, PAS_CHOISI};
  }
  int valeur = radio.value(adversaire);
  return {valeur / 4, valeur % 4};
}

void annoncer(int choix) {
  radio.advertise(manche * 4 + choix);
}

// Le choix de l'autre pour cette manche, ou AUCUN si la manche s'arrête là.
int attendreAutre() {
  while (!boutons.wasPressed(SteamiButton::MENU)) {
    Annonce autre = lireAutre();
    if (autre.manche == manche && autre.choix != PAS_CHOISI) {
      return autre.choix;
    }
    if (autre.manche > manche) {
      return AUCUN;  // l'autre carte est déjà à la manche suivante
    }
    attendre(100);
  }
  return AUCUN;
}

void changerDeMode() {
  aDeux = !aDeux;
  mesPoints = 0;
  sesPoints = 0;
  if (aDeux) {
    adversaire = "";
    radio.listen();
    annoncer(PAS_CHOISI);
  } else {
    radio.stopAdvertising();
  }
  Serial.println(aDeux ? "À deux" : "Contre la carte");
  inviter();
}

int lireCroix() {
  int choix = AUCUN;
  for (int i = 0; i < 3; i++) {
    if (boutons.wasPressed(TOUCHES[i])) {
      choix = i;
    }
  }
  return choix;
}

int choixDeLaCarte() {
  randomSeed(micros());  // l'instant de l'appui change à chaque fois
  return random(3);
}

// Annonce mon choix, puis attend celui de l'autre carte.
int choixDeLAutre(int monChoix) {
  // Rattraper l'autre carte si elle a déjà joué plus de manches
  Annonce autre = lireAutre();
  manche = max(manche, autre.manche);
  annoncer(monChoix);
  afficher("Mon choix", NOMS[monChoix], STEAMI_YELLOW);
  return attendreAutre();
}

void compterPoints(int monChoix, int sonChoix) {
  int resultat = (monChoix - sonChoix + 3) % 3;  // + 3 : jamais négatif
  if (resultat == 1) {
    mesPoints++;
  } else if (resultat == 2) {
    sesPoints++;
  }
  Serial.print(NOMS[monChoix]);
  Serial.print(" contre ");
  Serial.print(NOMS[sonChoix]);
  Serial.print(" : ");
  Serial.println(RESULTATS[resultat]);
  afficher(NOMS[sonChoix], RESULTATS[resultat], COULEURS[resultat]);
}

void jouer(int monChoix) {
  int sonChoix = aDeux ? choixDeLAutre(monChoix) : choixDeLaCarte();
  if (sonChoix != AUCUN) {
    compterPoints(monChoix, sonChoix);
    attendre(2500);  // le temps que l'autre carte entende l'annonce
    if (aDeux) {
      manche++;  // seules les manches à deux doivent rester d'accord
    }
  }
  if (aDeux) {
    annoncer(PAS_CHOISI);
  }
  inviter();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  inviter();
  Serial.println("Croix : gauche pierre, haut feuille, droite ciseaux");
}

void loop() {
  if (boutons.wasPressed(SteamiButton::MENU)) {
    changerDeMode();
  }
  int monChoix = lireCroix();
  if (monChoix != AUCUN) {
    jouer(monChoix);
  }
  attendre(30);
}
