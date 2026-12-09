// Activité « Consommation des annonces BLE », version simplifiée : mesure en
// boucle le courant moyen de la batterie (10 mesures, une toutes les 0,5 s, après
// 1 s de stabilisation) :
//   T     : témoin, radio allumée mais sans annonce ;
//   ADV R : annonce BLE rapide (toutes les 100 ms, nom STM32WB55_FAST) ;
//   ADV L : annonce BLE lente (toutes les 1 s, nom STM32WB55_SLOW).
// Chaque annonce, non connectable, porte une valeur aléatoire (0 à 255) en donnée
// constructeur : 2 octets petit-boutistes sans identifiant de fabricant.
// L'annonce démarre avant la stabilisation et s'arrête à la fin de sa série. Les
// 3 moyennes s'affichent à l'écran et les écarts au témoin partent sur le moniteur
// série (115200 bauds), puis la série recommence 5 s plus tard.
//
// Mesures valables sur batterie, USB débranché : avec l'USB, la jauge voit la
// charge (courant positif). Le courant est négatif en décharge, le croquis change
// son signe pour afficher une consommation positive. Sans jauge de batterie, le
// croquis le dit sur le moniteur série et à l'écran, puis attend.
//
// Version simplifiée de activites/battery-ble-mode, écrite avec SteamiRadio de la
// bibliothèque STeaMi : battery-ble-mode est la version complète, qui montre
// comment ça marche vraiment (STM32duinoBLE, trame écrite octet par octet).
// Jumelle du programme MicroPython main-vittascience.py de
// activites/battery-ble-mode (micropython-steami-sample). L'annonce a le même
// format. Elle diffère de battery-ble-mode :
//   - l'annonce dure jusqu'à la fin de sa série, sans la limite de 10 s ;
//   - les trois lignes de bilan sont écrites par subtitle(), en bas de l'écran,
//     au lieu des lignes centrées de afficherLignes().
//
// Matériel : jauge de batterie BQ27441, radio BLE et écran de la carte.

#include <STeaMi.h>
#include <SteamiRadio.h>

SteamiScreen ecran;
SteamiBattery batterie;
SteamiRadio radio;

// Attend ms millisecondes sans delay() : la radio n'annonce que dans
// radio.update(), appelé ici en boucle.
void attendre(uint32_t ms) {
  uint32_t debut = millis();
  while (millis() - debut < ms) {
    radio.update();
  }
}

// Moyenne de 10 lectures du courant, une toutes les 0,5 s, après 1 s de
// stabilisation.
float mesurerMoyenne() {
  attendre(1000);
  long somme = 0;
  for (int i = 0; i < 10; i++) {
    somme = somme - batterie.current();  // négatif en décharge : consommation positive
    attendre(500);
  }
  return (float)somme / 10;
}

// Annonce non connectable sous ce nom, avec une valeur aléatoire (0 à 255).
void annoncer(const char* nom, uint16_t intervalleMs) {
  radio.setInterval(intervalleMs);
  radio.advertise(nom, (int)random(256));
}

void afficherEcart(const char* nom, float courant, float temoin) {
  Serial.print(nom);
  Serial.print(courant, 2);
  Serial.print(" mA soit ");
  Serial.print(courant - temoin, 2);
  Serial.println(" mA d'écart du témoin");
}

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image de l'écran demande beaucoup de RAM
  if (!batterie.begin()) {
    Serial.print("Pas de jauge : ");
    Serial.println(batterie.error());
    ecran.clear();
    ecran.title("BATTERIE");
    ecran.subtitle("Pas de jauge", batterie.error());
    ecran.show();
    while (true) {
      delay(1000);
    }
  }
  radio.begin();  // radio allumée dès le témoin, sans écoute ni annonce
}

void loop() {
  Serial.println(">> TÉMOIN (repos)");
  float temoin = mesurerMoyenne();
  Serial.print("[TÉMOIN] Consommation : ");
  Serial.print(temoin, 2);
  Serial.println(" mA");

  Serial.println(">> Annonce rapide (intervalle 100 ms)");
  annoncer("STM32WB55_FAST", 100);
  float rapide = mesurerMoyenne();
  radio.stopAdvertising();
  afficherEcart("[ADV RAPIDE] Consommation : ", rapide, temoin);

  Serial.println(">> Annonce lente (intervalle 1 s)");
  annoncer("STM32WB55_SLOW", 1000);
  float lente = mesurerMoyenne();
  radio.stopAdvertising();
  afficherEcart("[ADV LENT] Consommation : ", lente, temoin);

  String t = "T: " + String(temoin, 1) + " mA";
  String r = "ADV R: " + String(rapide, 1) + " mA";
  String l = "ADV L: " + String(lente, 1) + " mA";
  ecran.clear();
  ecran.subtitle(t.c_str(), r.c_str(), l.c_str());
  ecran.show();
  delay(5000);  // la radio n'annonce plus : delay() suffit
  ecran.clear();
  ecran.show();
}
