// Communication : envoyer et recevoir des mesures nommées par radio.
//
// Jumeau du programme MicroPython communication/radio-mesures de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/communication/radio-mesures
//
// Le même croquis se téléverse sur deux cartes STeaMi ou plus : dans le groupe 3, le bouton A
// envoie la température sous le nom « temp » et le bouton B envoie l'humidité sous le nom
// « hum ». À la réception, chaque carte distingue la mesure grâce à son nom et l'affiche avec
// son unité sur l'écran et dans le moniteur série.
//
// Matériel : deux cartes STeaMi ou plus, équipées de la pile radio BLE HCI Layer. Même croquis
// sur toutes les révisions (la bibliothèque STeaMi choisit automatiquement les capteurs).

#include <STeaMi.h>
#include <SteamiRadio.h>
#include <math.h>

const uint8_t GROUPE = 3;

SteamiScreen ecran;
SteamiButtons boutons;
SteamiTemperature capteurTemperature;
SteamiHumidity capteurHumidite;
SteamiRadio radio;
bool pret = false;

// Efface l'écran sauf la bande du haut (un dixième de la hauteur), où la radio dessine ses icônes :
// ecran.clear() effacerait aussi l'icône de réception.
void effacerSousIcones() {
  int bande = ecran.height() / 10;
  ecran.rect(0, bande, ecran.width(), ecran.height() - bande, STEAMI_BLACK, true);
}

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image de l'écran demande beaucoup de mémoire
  boutons.begin();
  capteurTemperature.begin();
  capteurHumidite.begin();
  if (!radio.begin()) {
    Serial.print("Pas de radio : ");
    Serial.println(radio.error());
    return;
  }
  radio.setGroup(GROUPE);

  ecran.clear();
  ecran.title("Mesures radio");
  ecran.subtitle(radio.name().c_str());
  ecran.show();
  radio.showActivity(ecran);
  pret = true;
}

void loop() {
  if (!pret) {
    return;
  }
  radio.update();
  if (boutons.wasPressed(SteamiButton::A)) {
    float t = roundf(capteurTemperature.read() * 10.0f) / 10.0f;
    if (!isnan(t)) {
      Serial.print("Envoi temp = ");
      Serial.println(t, 1);
      radio.sendValue("temp", t);
    }
  }
  if (boutons.wasPressed(SteamiButton::B)) {
    float h = roundf(capteurHumidite.read() * 10.0f) / 10.0f;
    if (!isnan(h)) {
      Serial.print("Envoi hum = ");
      Serial.println(h, 1);
      radio.sendValue("hum", h);
    }
  }
  SteamiRadioMessage recu;
  while (radio.receive(recu)) {
    if (recu.name == "temp") {
      Serial.print(recu.sender);
      Serial.print(" temp : ");
      Serial.print(recu.value);
      Serial.println(" °C");
      effacerSousIcones();
      ecran.title("Température");
      ecran.value(recu.value.c_str(), "C");
      String source = String("De ") + recu.sender;
      ecran.subtitle(source.c_str());
      ecran.show();
    } else if (recu.name == "hum") {
      Serial.print(recu.sender);
      Serial.print(" hum : ");
      Serial.print(recu.value);
      Serial.println(" %");
      effacerSousIcones();
      ecran.title("Humidité");
      ecran.value(recu.value.c_str(), "%");
      String source = String("De ") + recu.sender;
      ecran.subtitle(source.c_str());
      ecran.show();
    }
  }
  delay(10);
}
