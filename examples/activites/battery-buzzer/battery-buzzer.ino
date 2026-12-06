// Activité « Consommation du buzzer » : portage du programme MicroPython
// activites/battery-buzzer de micropython-steami-sample.
//
// Mesure un témoin (buzzer muet), puis, pour 5 fréquences (200 à 4000 Hz) et 3 durées
// (200, 500 et 1000 ms), le courant moyen de la batterie et l'écart au témoin
// (10 mesures, une toutes les 0,5 s, après 2 s de stabilisation). Chaque résultat
// reste 2 s à l'écran et part sur le port série. Un seul passage : environ 2 min 45.
//
// Pendant tout un essai, le buzzer joue des bips de la durée choisie, séparés d'autant
// de silence. Le programme MicroPython jouait son bip avant la stabilisation, donc
// avant la mesure : il ne mesurait que le repos. tone() du cœur Arduino joue le son
// avec un timer, sans bloquer la mesure.
//
// Mesures valables sur batterie, USB débranché : avec l'USB, la jauge voit la charge
// (courant positif). Le courant est négatif en décharge, le croquis change son signe
// pour afficher une consommation positive.
//
// Sans jauge de batterie (BQ27441 absente, erreur E10), le croquis le dit sur le port série et
// à l'écran au lieu de mesurer 0 mA, puis attend sans rien faire (RESET le relance).

#include <SteamiBattery.h>
#include <SteamiScreen.h>

const int N_MESURES = 10;
const unsigned int FREQUENCES[] = {200, 500, 1000, 2000, 4000};  // Hz
const unsigned long DUREES[] = {200, 500, 1000};                  // ms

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

unsigned int frequence = 0;  // 0 : buzzer muet
unsigned long duree = 0;     // durée d'un bip, en ms
unsigned long debutBips = 0;
bool sonActif = false;

// Arrête le son et laisse la broche du buzzer au niveau bas (SPEAKER.off() en
// MicroPython).
void silence() {
  noTone(SPEAKER);  // arrête aussi le timer
  digitalWrite(SPEAKER, LOW);
}

// Attend ms millisecondes en jouant les bips : duree ms de son, duree ms de silence.
void attendre(unsigned long ms) {
  unsigned long debut = millis();
  while (millis() - debut < ms) {
    if (frequence > 0) {
      bool son = (millis() - debutBips) % (2 * duree) < duree;
      if (son != sonActif) {
        sonActif = son;
        if (son) {
          tone(SPEAKER, frequence);  // ne bloque pas : un timer joue le son
        } else {
          silence();
        }
      }
    }
  }
}

// Moyenne de N_MESURES lectures du courant, une toutes les 0,5 s. Avec une fréquence,
// les bips commencent avant les 2 s de stabilisation et s'arrêtent à la fin.
float mesurerMoyenne(unsigned int f, unsigned long d) {
  frequence = f;
  duree = d;
  if (frequence > 0) {
    debutBips = millis();
    sonActif = false;
    attendre(2000);  // stabilisation
  }
  long somme = 0;
  for (int i = 0; i < N_MESURES; i++) {
    somme += -batterie.current();  // négatif en décharge : consommation positive
    attendre(500);
  }
  frequence = 0;
  silence();
  return (float)somme / N_MESURES;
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
  pinMode(SPEAKER, OUTPUT);
  digitalWrite(SPEAKER, LOW);

  Serial.println("==== Mesure consommation buzzer ====");
  float temoin = mesurerMoyenne(0, 0);  // buzzer muet
  Serial.print("Conso témoin (buzzer OFF): ");
  Serial.print(temoin, 2);
  Serial.println(" mA");

  for (unsigned int f : FREQUENCES) {
    for (unsigned long d : DUREES) {
      float courant = mesurerMoyenne(f, d);
      Serial.print("Freq: ");
      Serial.print(f);
      Serial.print(" Hz | Duree: ");
      Serial.print(d);
      Serial.print(" ms | Conso: ");
      Serial.print(courant, 2);
      Serial.print(" mA | Diff: ");
      Serial.print(courant - temoin, 2);
      Serial.println(" mA");

      ecran.clear();
      String lignes[] = {
          "Freq : " + String(f) + "Hz",
          "Duree: " + String(d) + "ms",
          "Conso: " + String(courant, 1) + "mA",
          "Diff : " + String(courant - temoin, 1) + "mA",
      };
      afficherLignes(lignes, 4);
      ecran.show();
      delay(2000);

      ecran.clear();  // écran vide avant l'essai suivant
      ecran.show();
      delay(1000);
    }
  }
  Serial.println("==== Fin des mesures ====");
}

void loop() {}
