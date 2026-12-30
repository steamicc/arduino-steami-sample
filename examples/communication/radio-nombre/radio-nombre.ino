// Communication : envoyer et recevoir un nombre par radio (dé radio).
//
// Jumeau du programme MicroPython communication/radio-nombre de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/communication/radio-nombre
//
// Le même croquis se téléverse sur deux cartes STeaMi ou plus : un appui sur le bouton A tire
// un nombre entier au hasard entre 1 et 6 et l'envoie aux cartes du groupe 2. À la réception,
// chaque carte affiche le nombre reçu sur l'écran et dans le moniteur série.
//
// Pour envoyer un nombre seul (comme le bloc « [Radio] envoyer le nombre »), sendValue() prend
// un nom vide ("").
//
// Matériel : deux cartes STeaMi ou plus, équipées de la pile radio BLE HCI Layer.

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 2;

SteamiScreen ecran;
SteamiButtons boutons;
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
  if (!radio.begin()) {
    Serial.print("Pas de radio : ");
    Serial.println(radio.error());
    return;
  }
  radio.setGroup(GROUPE);
  randomSeed(micros());

  ecran.clear();
  ecran.title("Dé radio");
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
    int de = random(1, 7);  // entier de 1 à 6
    Serial.print("Envoi : ");
    Serial.println(de);
    radio.sendValue("", de);
  }
  SteamiRadioMessage recu;
  while (radio.receive(recu)) {
    // Nombre seul : genre 1 (entier) ou 2 (flottant), avec nom vide.
    if ((recu.kind == 1 || recu.kind == 2) && recu.name.length() == 0) {
      Serial.print(recu.sender);
      Serial.print(" : ");
      Serial.println(recu.value);
      effacerSousIcones();
      ecran.title("Dé radio");
      ecran.value(recu.value.c_str());
      String source = String("De ") + recu.sender;
      ecran.subtitle(source.c_str());
      ecran.show();
    }
  }
  delay(10);
}
