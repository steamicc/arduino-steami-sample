// Fiche I-Novmicro : fabriquer un minuteur électronique.
//
// D'après la fiche Fabriquer un minuteur électronique du wiki du LAB (I-Novmicro #2), adaptée de Let's STEAM, CC BY-SA 4.0.
// Jumeau du programme MicroPython i14-minuteur de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i14-minuteur
//
// Minuteur à œufs. Le menu propose trois durées : A pour 3 minutes (œuf à la coque), B pour
// 6 minutes (œuf mollet), MENU pour 9 minutes (œuf dur) ; les autres boutons sont ignorés. Le temps
// restant s'affiche ensuite au format MM:SS, avec une barre qui se vide. À zéro, l'alarme sonne,
// puis le menu revient. Le temps se calcule toujours depuis le départ : il ne dérive pas.
//
// Matériel : les boutons A, B et MENU, l'écran et le haut-parleur de la carte, sur toutes les
// révisions. Aucun montage.
// Bibliothèque STeaMi 0.75.0 ou plus récente.

#include <STeaMi.h>

constexpr int MINUTES_COQUE = 3;
constexpr int MINUTES_MOLLET = 6;
constexpr int MINUTES_DUR = 9;
constexpr unsigned long PAUSE_MS = 100;

SteamiScreen ecran;
SteamiButtons boutons;

void afficherMenu() {
  char ligneA[16];
  char ligneB[16];
  char ligneMenu[16];
  snprintf(ligneA, sizeof(ligneA), "A : %d min", MINUTES_COQUE);
  snprintf(ligneB, sizeof(ligneB), "B : %d min", MINUTES_MOLLET);
  snprintf(ligneMenu, sizeof(ligneMenu), "MENU : %d min", MINUTES_DUR);

  ecran.clear();
  ecran.title("Minuteur");
  ecran.text("Choisir :", SteamiAt::CENTER);
  ecran.subtitle(ligneA, ligneB, ligneMenu);
  ecran.show();
}

int minutesChoisies(SteamiButton bouton) {
  if (bouton == SteamiButton::A) {
    return MINUTES_COQUE;
  }
  if (bouton == SteamiButton::B) {
    return MINUTES_MOLLET;
  }
  if (bouton == SteamiButton::MENU) {
    return MINUTES_DUR;
  }
  return 0;
}

void afficherTemps(long restantMs, long dureeMs) {
  // Arrondi à la seconde supérieure : 00:00 ne s'affiche qu'à la fin.
  int secondes = (restantMs + 999) / 1000;
  char texte[16];
  snprintf(texte, sizeof(texte), "%02d:%02d", secondes / 60, secondes % 60);
  ecran.clear();
  ecran.title("Minuteur");
  ecran.value(texte, nullptr, SteamiAt::CENTER, "Temps restant");
  ecran.bar(restantMs, dureeMs);
  ecran.show();
}

void decompter(long dureeMs) {
  unsigned long debut = millis();
  long restantMs = dureeMs;
  while (restantMs > 0) {
    afficherTemps(restantMs, dureeMs);
    delay(PAUSE_MS);
    restantMs = dureeMs - static_cast<long>(millis() - debut);
  }
}

void jouerNote(unsigned int frequence, unsigned long dureeMs, unsigned long silenceMs) {
  tone(SPEAKER, frequence, dureeMs);
  delay(dureeMs + silenceMs);
}

void sonnerAlarme() {
  ecran.clear();
  ecran.title("Minuteur");
  ecran.value("00:00");
  ecran.subtitle("Temps écoulé !");
  ecran.show();
  for (int i = 0; i < 3; i++) {
    jouerNote(880, 150, 80);
    jouerNote(660, 150, 80);
    jouerNote(440, 300, 200);
  }
}

void setup() {
  ecran.begin();
  boutons.begin();
}

void loop() {
  afficherMenu();
  int minutes = minutesChoisies(boutons.waitForPress());
  if (minutes > 0) {
    decompter(minutes * 60000L);
    sonnerAlarme();
  }
}
