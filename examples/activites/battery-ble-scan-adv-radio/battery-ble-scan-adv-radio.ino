// Activité « Consommation du scan et des annonces BLE », version simplifiée :
// mesure en boucle le courant moyen de la batterie (10 mesures, une toutes les
// 0,5 s) :
//   T : témoin, sans scan ni annonce ;
//   S : pendant l'écoute, qui affiche sur le moniteur série (115200 bauds) la
//       valeur reçue des autres cartes STeaMi-xxxx ;
//   A : pendant une annonce non connectable (toutes les 150 ms) qui envoie une
//       valeur aléatoire de 0 à 100.
// S et A commencent par 2 s de stabilisation. L'écran affiche le nom de la carte,
// STeaMi-XXXX, et les 3 moyennes ; les écarts au témoin partent sur le moniteur
// série.
//
// Mesures valables sur batterie, USB débranché : avec l'USB, la jauge voit la
// charge (courant positif). Le courant est négatif en décharge, le croquis change
// son signe pour afficher une consommation positive. Sans jauge de batterie, le
// croquis le dit sur le moniteur série et à l'écran, puis attend.
//
// Version simplifiée de activites/battery-ble-scan-adv, écrite avec SteamiRadio
// de la bibliothèque STeaMi : battery-ble-scan-adv est la version complète, qui
// montre comment ça marche vraiment (STM32duinoBLE, trame écrite et lue octet par
// octet). Jumelle du programme MicroPython main-vittascience.py de
// activites/battery-ble-scan-adv (micropython-steami-sample). L'annonce a le même
// format (le nom complet, puis la valeur en int16 petit-boutiste sans identifiant
// de fabricant) : une carte avec ce croquis et une carte avec battery-ble-scan-adv
// s'entendent pendant leur écoute. Elle diffère de battery-ble-scan-adv :
//   - pendant S, la radio écoute par fenêtres de 300 ms enchaînées (au lieu d'un
//     seul scan actif), et la valeur reçue d'une carte s'écrit au plus une fois
//     par mesure (toutes les 0,5 s) ;
//   - l'annonce s'arrête à la fin de sa série, sans durer au moins 5 s ;
//   - le nom STeaMi-XXXX vient de l'identifiant unique de la puce : il reste le
//     même d'un démarrage à l'autre, et c'est celui du programme MicroPython sur
//     la même carte (au lieu de la fin de l'adresse Bluetooth, tirée au hasard à
//     chaque démarrage) ;
//   - le bilan montre le nom de la carte en titre et les trois moyennes en
//     sous-titre (subtitle() écrit 3 lignes au plus), au lieu de quatre lignes
//     centrées.
//
// Matériel : jauge de batterie BQ27441, radio BLE et écran de la carte.

#include <STeaMi.h>
#include <SteamiRadio.h>

SteamiScreen ecran;
SteamiBattery batterie;
SteamiRadio radio;

String nomCarte;
String cartes[SteamiRadio::MAX_DEVICES];

// Attend ms millisecondes sans delay() : la radio n'écoute et n'annonce que dans
// radio.update(), appelé ici en boucle.
void attendre(uint32_t ms) {
  uint32_t debut = millis();
  while (millis() - debut < ms) {
    radio.update();
  }
}

// Moyenne de 10 lectures du courant, une toutes les 0,5 s, après 2 s de
// stabilisation quand stabiliser est vrai. Écrit la valeur reçue des autres
// cartes STeaMi.
float mesurerMoyenne(bool stabiliser) {
  if (stabiliser) {
    attendre(2000);
  }
  long somme = 0;
  for (int i = 0; i < 10; i++) {
    somme = somme - batterie.current();  // négatif en décharge : consommation positive
    int n = radio.devices(cartes, SteamiRadio::MAX_DEVICES, "STeaMi");
    for (int k = 0; k < n; k++) {
      if (radio.received(cartes[k]) && radio.hasValue(cartes[k])) {
        Serial.print("Reçu de ");
        Serial.print(cartes[k]);
        Serial.print(" : ");
        Serial.println(radio.value(cartes[k]));
      }
    }
    attendre(500);
  }
  return (float)somme / 10;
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
  nomCarte = radio.name();
  Serial.print("Nom de la carte : ");
  Serial.println(nomCarte);
  radio.setInterval(150);
}

void loop() {
  Serial.println("Tâche BLE : début du scan...");
  ecran.clear();
  ecran.subtitle("Mesure en", "cours ...");
  ecran.show();
  float temoin = mesurerMoyenne(false);
  Serial.print("[Conso TÉMOIN] ");
  Serial.print(temoin, 2);
  Serial.println(" mA");

  Serial.println(">> SCAN : début");
  radio.listen();
  float scan = mesurerMoyenne(true);
  Serial.println(">> SCAN : fin");
  radio.listen(false);
  afficherEcart("[Conso SCAN] ", scan, temoin);
  attendre(1000);

  Serial.println(">> ADV : début");
  int valeurAnnonce = random(101);  // 0 à 100
  radio.advertise(nomCarte, valeurAnnonce);
  float annonce = mesurerMoyenne(true);
  Serial.println(">> ADV : fin");
  radio.stopAdvertising();
  Serial.print("Annonce terminée. Valeur aléatoire envoyée : ");
  Serial.println(valeurAnnonce);
  afficherEcart("[Conso ADV] ", annonce, temoin);
  attendre(2000);

  String t = "T : " + String(temoin, 2) + " mA";
  String s = "S : " + String(scan, 2) + " mA";
  String a = "A : " + String(annonce, 2) + " mA";
  ecran.clear();
  ecran.title(nomCarte.c_str());
  ecran.subtitle(t.c_str(), s.c_str(), a.c_str());
  ecran.show();
  attendre(5000);
  ecran.clear();
  ecran.show();
}
