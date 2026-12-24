// Petit projet : une alarme de porte.
//
// Deux cartes avec ce même croquis. La première se fixe sur le cadre d'une
// porte, avec un aimant collé sur la porte juste en face : au démarrage, y
// appuyer sur A, puis suivre l'écran, qui demande d'appuyer sur A porte
// ouverte, puis porte fermée. La seconde reste avec soi : y appuyer sur B.
// Quand la porte s'ouvre, l'aimant s'éloigne, et la seconde sonne. A arrête la
// sonnerie.
//
// La première carte retient le champ magnétique porte ouverte, sur les trois
// axes x, y et z. La force seule ne suffit pas : selon sa place, un aimant
// l'augmente ou la diminue. Ensuite, la porte est fermée quand le champ a
// beaucoup changé, quel que soit le sens de l'aimant, et ouverte quand il est
// presque revenu. Entre les deux limites, l'état ne change pas : l'alarme
// n'hésite pas. Une fois le champ retenu, la carte ne doit plus bouger. Porte
// fermée, si l'aimant est trop loin, elle demande de le rapprocher.
//
// Elle annonce sans arrêt « 1 » (ouverte) ou « 0 » (fermée). La seconde peut
// donc aussi dire que la première ne répond plus : une alarme en panne ne doit
// pas passer pour une porte fermée.
//
// Pour aller plus loin : compter les ouvertures, ou prévenir quand la porte
// reste ouverte une minute.
//
// Matériel : deux cartes, toutes les révisions, avec la pile radio BLE HCI
// Layer : magnétomètre, écran, buzzer et boutons A et B. Un aimant.

#include <SteamiScreen.h>
#include <SteamiButtons.h>
#include <SteamiMagnetometer.h>
#include <SteamiRadio.h>

// Le même nom sur les deux cartes, différent de celui des voisins
const char* NOM = "Porte";
// En microteslas : porte ouverte en dessous, fermée au-dessus du double
const float LIMITE_UT = 350;

SteamiScreen ecran;
SteamiButtons boutons;
SteamiMagnetometer magnetometre;
SteamiRadio radio;

// Ce que fait la carte
enum Role { A_CHOISIR, ETALONNER, SURVEILLER, RECEVOIR };
Role role = A_CHOISIR;

// Ce que l'on sait de la porte ; les deux premiers nombres passent par la radio
const int FERMEE = 0;
const int OUVERTE = 1;
const int INCONNU = -1;
int porte = INCONNU;

SteamiVector champOuvert;  // le champ retenu porte ouverte
bool sonne = false;

void afficher(const char* titre, const char* texte, SteamiRgb couleur, const char* bas = "") {
  ecran.clear();
  ecran.title(titre);
  // En grand, sauf si le texte est trop large pour l'écran
  bool enGrand = ecran.textWidth(texte, 2) <= ecran.width() * 3 / 4;
  ecran.text(texte, SteamiAt::CENTER, couleur, enGrand ? 2 : 1);
  ecran.subtitle(bas);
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

// Le champ moyen sur les trois axes, après un appui sur A.
SteamiVector mesurer(const char* consigne) {
  afficher("Capteur", consigne, STEAMI_GRAY, "Puis A");
  boutons.wasPressed(SteamiButton::A);  // oublier un appui fait trop tôt
  while (!boutons.wasPressed(SteamiButton::A)) {
    delay(20);
  }
  SteamiVector moyenne = {0, 0, 0};
  for (int i = 0; i < 10; i++) {
    SteamiVector champ = magnetometre.read();
    moyenne.x += champ.x / 10;
    moyenne.y += champ.y / 10;
    moyenne.z += champ.z / 10;
    delay(50);
  }
  return moyenne;
}

// Ce qui sépare deux champs : la somme des différences sur les trois axes.
float ecart(SteamiVector a, SteamiVector b) {
  return fabsf(a.x - b.x) + fabsf(a.y - b.y) + fabsf(a.z - b.z);
}

void signalerPanne() {
  Serial.println("Le magnétomètre ne répond pas");
  afficher("Capteur", "Absent", STEAMI_RED);
}

// Retient le champ porte ouverte, puis vérifie que l'aimant le change assez.
void etalonner() {
  champOuvert = mesurer("Ouvrir");
  float effet = ecart(mesurer("Fermer"), champOuvert);
  if (isnan(effet)) {
    signalerPanne();
    delay(2500);
    return;
  }
  Serial.print("Effet de l'aimant : ");
  Serial.print(lrintf(effet));
  Serial.println(" uT");
  if (effet > 2 * LIMITE_UT) {
    role = SURVEILLER;
    return;
  }
  Serial.println("L'aimant est trop loin");
  afficher("Capteur", "Rapprocher", STEAMI_RED, "l'aimant");
  delay(2500);
}

// La carte de la porte : annonce chaque changement.
void surveiller() {
  float change = ecart(magnetometre.read(), champOuvert);
  if (isnan(change) && porte != INCONNU) {
    // Le capteur ne répond plus : se taire, l'autre carte dira « Muet »
    porte = INCONNU;
    radio.stopAdvertising();
    signalerPanne();
  }
  int avant = porte;
  if (change > 2 * LIMITE_UT) {
    porte = FERMEE;
  } else if (change < LIMITE_UT) {
    porte = OUVERTE;
  }
  if (porte != avant) {
    const char* texte = porte == OUVERTE ? "Ouverte" : "Fermée";
    radio.advertise(NOM, porte);
    Serial.println(texte);
    afficher("Capteur", texte, porte == OUVERTE ? STEAMI_RED : STEAMI_GREEN);
  }
  attendre(100);
}

void montrerPorte() {
  if (porte == INCONNU) {
    Serial.println("Capteur muet");
    afficher("Alarme", "Muet", STEAMI_GRAY, "Capteur ?");
  } else if (porte == OUVERTE) {
    Serial.println("Ouverte !");
    afficher("Alarme", "Ouverte", STEAMI_RED, "A : silence");
  } else {
    Serial.println("Fermée");
    afficher("Alarme", "Fermée", STEAMI_GREEN);
  }
}

// La carte que l'on garde : sonne quand la porte s'ouvre.
void recevoir() {
  int etat = INCONNU;  // sans annonce, la carte de la porte ne répond plus
  if (radio.hasValue(NOM)) {
    etat = radio.value(NOM);
  }
  if (etat != porte) {
    porte = etat;
    sonne = porte == OUVERTE;
    montrerPorte();
  }
  if (boutons.wasPressed(SteamiButton::A)) {
    sonne = false;
    noTone(SPEAKER);
  }
  if (sonne) {
    tone(SPEAKER, 1200, 120);
    attendre(180);
    tone(SPEAKER, 900, 120);
    attendre(180);
  } else {
    attendre(50);
  }
}

void choisirRole() {
  if (boutons.waitForPress() == SteamiButton::B) {
    afficher("Alarme", "Écoute...", STEAMI_GRAY);
    radio.listen();
    role = RECEVOIR;
  } else {
    magnetometre.begin();
    role = ETALONNER;
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();
  boutons.begin();
  ecran.clear();
  ecran.title("Alarme");
  ecran.text("A : la porte", SteamiAt::CENTER, STEAMI_GREEN);
  ecran.subtitle("B : avec moi");
  ecran.show();
  Serial.println("A : carte de la porte. B : carte à garder avec soi");
}

void loop() {
  if (role == A_CHOISIR) {
    choisirRole();
  } else if (role == ETALONNER) {
    etalonner();
  } else if (role == SURVEILLER) {
    surveiller();
  } else {
    recevoir();
  }
}
