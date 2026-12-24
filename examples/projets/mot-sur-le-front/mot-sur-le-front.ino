// Petit projet : deviner le mot sur son front.
//
// Tenir la carte contre son front, l'écran vers les autres. Ils décrivent le
// mot sans le dire. Trouvé : baisser la tête, écran vers le sol. Trop dur :
// lever la tête, écran vers le plafond. Il faut se redresser entre deux mots.
// La partie dure une minute.
//
// MOTS se remplace facilement : animaux, métiers, notions du cours. Les mots
// sortent dans le désordre, et aucun ne revient avant que tous soient passés.
//
// Pour aller plus loin : afficher à la fin la liste des mots passés, ou jouer
// en deux équipes.
//
// Matériel : l'accéléromètre, l'écran, le buzzer et le bouton A de la carte,
// sur toutes les révisions. Sur batterie, c'est plus pratique.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiAccelerometer.h>

SteamiScreen ecran;
SteamiButtons boutons;
SteamiAccelerometer accelerometre;

const long DUREE_MS = 60000;
const char* const MOTS[] = {
  "Volcan", "Girafe", "Robot", "Pizza", "Fusée", "Piano", "Hibou",
  "Vélo", "Château", "Orage", "Pirate", "Cactus", "Guitare", "Requin",
  "Igloo", "Tortue", "Aimant", "Lune", "Phare", "Jongleur",
};
const int NOMBRE_DE_MOTS = sizeof(MOTS) / sizeof(MOTS[0]);

const char* paquet[NOMBRE_DE_MOTS];  // les mots, dans le désordre
int restants = 0;                    // ceux du paquet qui ne sont pas encore sortis

// Remplir le paquet, puis échanger chaque mot avec un autre pris au hasard.
void melanger() {
  for (int i = 0; i < NOMBRE_DE_MOTS; i++) {
    paquet[i] = MOTS[i];
  }
  for (int i = NOMBRE_DE_MOTS - 1; i > 0; i--) {
    int j = random(0, i + 1);
    const char* echange = paquet[i];
    paquet[i] = paquet[j];
    paquet[j] = echange;
  }
  restants = NOMBRE_DE_MOTS;
}

const char* tirerMot() {
  if (restants == 0) {
    melanger();
  }
  restants--;
  return paquet[restants];
}

void dessinerMot(const char* mot, long reste) {
  ecran.clear();
  if (mot != nullptr) {
    ecran.gauge(reste / 1000.0f, 0, DUREE_MS / 1000, STEAMI_YELLOW);
    // En grand, sauf si le mot est trop large pour l'écran
    bool enGrand = ecran.textWidth(mot, 2) <= ecran.width() * 3 / 4;
    ecran.text(mot, SteamiAt::CENTER, STEAMI_WHITE, enGrand ? 2 : 1);
  } else {
    ecran.text("Redresse-toi");
  }
  ecran.show();
}

void annoncer(const char* resultat, const char* mot) {
  Serial.print(resultat);
  Serial.println(mot);
}

// Une partie ; renvoie le nombre de mots trouvés.
int jouer() {
  int trouves = 0;
  restants = 0;               // un nouveau paquet à chaque partie
  const char* mot = nullptr;  // pas de mot tant que la tête n'est pas droite
  unsigned long debut = millis();
  while (true) {
    long reste = DUREE_MS - (long)(millis() - debut);
    if (reste <= 0) {
      return trouves;
    }
    const char* position = accelerometre.orientation();
    bool versLeSol = strcmp(position, "SCREEN_DOWN") == 0;
    bool versLePlafond = strcmp(position, "SCREEN_UP") == 0;
    if (versLeSol && mot != nullptr) {
      trouves++;
      annoncer("Trouvé : ", mot);
      tone(SPEAKER, 1320, 150);
      mot = nullptr;
    } else if (versLePlafond && mot != nullptr) {
      annoncer("Passé : ", mot);
      tone(SPEAKER, 220, 150);
      mot = nullptr;
    } else if (!versLeSol && !versLePlafond && mot == nullptr) {
      mot = tirerMot();
    }
    dessinerMot(mot, reste);
    delay(50);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  accelerometre.begin();
  ecran.clear();
  ecran.title("Sur le front");
  ecran.text("A : partir");
  ecran.show();
  Serial.println("A pour partir, puis carte contre le front");
}

void loop() {
  while (!boutons.wasPressed(SteamiButton::A)) {
    delay(50);
  }
  randomSeed(micros());  // l'instant de l'appui change à chaque partie

  int trouves = jouer();
  Serial.print("Mots trouvés : ");
  Serial.println(trouves);
  tone(SPEAKER, 440, 800);
  ecran.clear();
  ecran.title("Fini !");
  ecran.value(trouves, "mots");
  ecran.subtitle("A : rejouer", STEAMI_GREEN);
  ecran.show();
  boutons.wasPressed(SteamiButton::A);  // oublier un appui fait pendant la partie
}
