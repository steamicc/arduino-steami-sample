// Activité « Consommation des LED » : portage du programme MicroPython
// activites/battery-led de micropython-steami-sample.
//
// Mesure le courant moyen de la batterie (10 mesures, une par seconde, après 2 s de
// stabilisation) LED éteintes (témoin), puis avec la LED rouge, verte, bleue, les
// paires et les trois ensemble. Affiche les 8 moyennes à l'écran et les écarts au
// témoin sur le port série, puis recommence 10 s plus tard.
//
// Mesures valables sur batterie, USB débranché : avec l'USB, la jauge voit la charge
// (courant positif). Le courant est négatif en décharge, le croquis change son signe
// pour afficher une consommation positive. La jauge donne un entier en mA, moyenné sur
// environ une seconde : l'écart dû à une LED reste près du bruit.
//
// Sans jauge de batterie (BQ27441 absente, erreur E10), le croquis le dit sur le port série et
// à l'écran au lieu de mesurer 0 mA, puis attend sans rien faire (RESET le relance).

#include <SteamiBattery.h>
#include <SteamiScreen.h>

const int N_MESURES = 10;

SteamiScreen ecran;
SteamiBattery batterie;

// --- Affichage de lignes centrées (show_lines du programme MicroPython) ----

// Vrai si le texte, centré, haut de h pixels à partir de la ligne y, tient dans le
// cercle de l'écran.
bool dansLeCercle(const String& texte, int y, int h) {
  long cy = ecran.centerY();
  long dy = max(labs(y - cy), labs(y + h - 1 - cy));
  long w = ecran.textWidth(texte.c_str());
  long r = ecran.radius();
  return w * w + 4 * dy * dy <= 4 * r * r;
}

// Dessine n lignes centrées, empilées au milieu de l'écran. ecart : espace entre deux
// lignes, en huitièmes de la hauteur du texte ; sur l'écran rond, il diminue jusqu'à 0
// pour que toutes les lignes tiennent dans le cercle.
void afficherLignes(const String lignes[], int n, int ecart = 2) {
  int h = ecran.textHeight();
  int pas = h;
  int haut = 0;
  for (int g = ecart; g >= 0; g--) {
    pas = h + h * g / 8;
    haut = (ecran.height() - (n - 1) * pas - h) / 2;
    bool tout = true;
    for (int i = 0; i < n && tout; i++) {
      tout = dansLeCercle(lignes[i], haut + i * pas, h);
    }
    if (tout) {
      break;
    }
  }
  for (int i = 0; i < n; i++) {
    const char* t = lignes[i].c_str();
    ecran.text(t, (ecran.width() - ecran.textWidth(t)) / 2, haut + i * pas);
  }
}

// --- Mesure ------------------------------------------------------------------

// Allume (ou éteint) les LED choisies.
void allumer(bool rouge, bool verte, bool bleue) {
  digitalWrite(LED_RED, rouge ? HIGH : LOW);
  digitalWrite(LED_GREEN, verte ? HIGH : LOW);
  digitalWrite(LED_BLUE, bleue ? HIGH : LOW);
}

// Moyenne de N_MESURES lectures du courant, une par seconde.
float mesurerMoyenne() {
  long somme = 0;
  for (int i = 0; i < N_MESURES; i++) {
    somme += -batterie.current();  // négatif en décharge : consommation positive
    delay(1000);
  }
  return (float)somme / N_MESURES;
}

// Moyenne avec les LED choisies allumées, après 2 s de stabilisation.
float mesurerLeds(bool rouge, bool verte, bool bleue) {
  allumer(rouge, verte, bleue);
  delay(2000);  // stabilisation
  float moyenne = mesurerMoyenne();
  allumer(false, false, false);
  return moyenne;
}

void afficherEcart(const char* nom, float courant, float temoin) {
  Serial.print(nom);
  Serial.print(courant, 2);
  Serial.print(" mA soit ");
  Serial.print(courant - temoin, 2);
  Serial.println(" mA d'ecart avec temoin");
}

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image prend beaucoup de mémoire
  if (!batterie.begin()) {
    Serial.print("No battery gauge: ");
    Serial.println(batterie.error());
    ecran.clear();
    ecran.title("BATTERY");
    ecran.subtitle("No battery gauge", batterie.error());
    ecran.show();
    while (true) {
      delay(1000);
    }
  }
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);
  allumer(false, false, false);
}

void loop() {
  ecran.clear();
  ecran.show();
  delay(1000);  // pause avant les mesures

  float temoin = mesurerMoyenne();  // LED éteintes
  float rouge = mesurerLeds(true, false, false);
  float verte = mesurerLeds(false, true, false);
  float bleue = mesurerLeds(false, false, true);
  float rv = mesurerLeds(true, true, false);
  float rb = mesurerLeds(true, false, true);
  float vb = mesurerLeds(false, true, true);
  float toutes = mesurerLeds(true, true, true);

  ecran.clear();
  String lignes[] = {
      "T : " + String(temoin, 1) + " mA",
      "R : " + String(rouge, 1) + " mA",
      "V : " + String(verte, 1) + " mA",
      "B : " + String(bleue, 1) + " mA",
      "R+V : " + String(rv, 1) + " mA",
      "R+B : " + String(rb, 1) + " mA",
      "V+B : " + String(vb, 1) + " mA",
      "All : " + String(toutes, 1) + " mA",
  };
  afficherLignes(lignes, 8);
  ecran.show();

  Serial.println("========== Resultats ==========");
  Serial.print("Temoin : ");
  Serial.print(temoin, 2);
  Serial.println(" mA");
  afficherEcart("Rouge: ", rouge, temoin);
  afficherEcart("Vert : ", verte, temoin);
  afficherEcart("Bleu : ", bleue, temoin);
  afficherEcart("Rouge + Vert: ", rv, temoin);
  afficherEcart("Rouge + Bleu: ", rb, temoin);
  afficherEcart("Vert + Bleu : ", vb, temoin);
  afficherEcart("Toutes LEDs: ", toutes, temoin);

  delay(10000);  // avant de relancer les mesures
}
