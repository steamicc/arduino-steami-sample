// I-Novmicro i16 : station météo à plusieurs cartes, carte collectrice.
//
// Jumeau du programme MicroPython inovmicro/i16-station-collectrice de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/inovmicro/i16-station-collectrice
//
// La carte écoute le groupe 1. Elle reconnaît chaque mesure à son nom (« temp », « hum » ou
// « pres »), garde la dernière valeur de chacune et redessine l'écran : la température en grand,
// puis la pression et l'humidité. Deux tirets remplacent une mesure qui n'est pas encore arrivée.
//
// Les cartes émettrices ont le croquis i16-station-emettrice.
//
// Matériel : deux à quatre cartes STeaMi équipées de la pile radio BLE HCI Layer : une collectrice
// et une à trois émettrices. Même croquis sur toutes les révisions.

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 1;

SteamiScreen ecran;
SteamiRadio radio;
bool pret = false;
String temperature = "--";
String humidite = "--";
String pression = "--";

// Redessine l'écran avec la dernière valeur de chaque mesure.
void afficher() {
  String ligne1 = pression + " hPa";
  String ligne2 = humidite + " %";
  ecran.clear();
  ecran.title("Station");
  ecran.value(temperature.c_str(), "°C");
  ecran.subtitle(ligne1.c_str(), ligne2.c_str());
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image de l'écran demande beaucoup de mémoire
  if (!radio.begin()) {
    Serial.print("Pas de radio : ");
    Serial.println(radio.error());
    return;
  }
  radio.setGroup(GROUPE);
  afficher();
  pret = true;
}

void loop() {
  if (!pret) {
    return;
  }
  radio.update();
  SteamiRadioMessage recu;
  while (radio.receive(recu)) {
    if (recu.name == "temp") {
      temperature = recu.value;
    } else if (recu.name == "hum") {
      humidite = recu.value;
    } else if (recu.name == "pres") {
      pression = recu.value;
    }
    Serial.print(recu.sender);
    Serial.print(" : ");
    Serial.print(recu.name);
    Serial.print(" = ");
    Serial.println(recu.value);
    afficher();
  }
  delay(10);
}
