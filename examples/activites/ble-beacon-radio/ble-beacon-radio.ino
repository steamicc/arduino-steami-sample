// Balise BLE, version simplifiée : la carte annonce son nom STeaMi-XXXX et sa
// température dans les données fabricant d'une annonce non connectable, toutes
// les 200 ms. L'écran montre la température et le nom annoncé. Une application
// de scan BLE (nRF Connect, LightBlue...) lit la trame.
//
// Version simplifiée de activites/ble-beacon, écrite avec SteamiRadio de la
// bibliothèque STeaMi : ble-beacon est la version complète, qui montre comment
// ça marche vraiment (STM32duinoBLE, trame écrite octet par octet). Jumelle du
// programme MicroPython main-vittascience.py de activites/ble-beacon
// (micropython-steami-sample). Elle diffère de ble-beacon :
//   - la trame est celle de SteamiRadio et des blocs Bluetooth : le nom complet
//     (0x09), puis les données fabricant (0xFF) avec la seule température x 100
//     en int16 petit-boutiste, sans drapeaux (0x01) ni identifiant de fabricant
//     0xFFFF. Dans nRF Connect, une carte à 21,37 °C donne 0x5908 comme données
//     fabricant (0x0859 = 2137), sans fabricant reconnu ;
//   - le nom STeaMi-XXXX vient de l'identifiant unique de la puce : il reste le
//     même d'un démarrage à l'autre, et c'est celui du programme MicroPython sur
//     la même carte (au lieu de la fin de l'adresse Bluetooth, tirée au hasard à
//     chaque démarrage) ;
//   - une seule boucle lit le capteur, met à jour l'annonce et l'écran chaque
//     seconde (au lieu de l'écran redessiné toutes les 500 ms).
//
// Matériel : radio BLE, capteur de température et écran de la carte.
// À observer : la balise apparaît dans l'application sous son nom STeaMi-XXXX ;
// chauffer le capteur avec un doigt change les données fabricant en moins d'une
// seconde.

#include <STeaMi.h>
#include <SteamiRadio.h>


SteamiScreen ecran;
SteamiTemperature capteur;
SteamiRadio radio;

String nomAppareil;
float temperature = 0.0f;

// Attend ms millisecondes sans delay() : la radio n'alterne et n'écoute que dans
// radio.update(), appelé ici en boucle.
void attendre(uint32_t ms) {
  uint32_t debut = millis();
  while (millis() - debut < ms) {
    radio.update();
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image de l'écran demande beaucoup de RAM
  capteur.begin();
  nomAppareil = radio.name();
  Serial.print("Nom de la carte : ");
  Serial.println(nomAppareil);
  radio.setInterval(200);
}

void loop() {
  float valeur = capteur.read();
  // read() renvoie NAN quand aucun capteur ne répond : garder la dernière valeur.
  if (!isnan(valeur)) {
    temperature = valeur;
  }
  radio.advertise(nomAppareil, (int)(temperature * 100));  // centièmes de degré
  ecran.clear();
  ecran.title("BALISE BLE");
  ecran.value(temperature, "C");  // une décimale
  ecran.subtitle(nomAppareil.c_str(), "Annonce en cours");
  ecran.show();
  attendre(1000);
}
