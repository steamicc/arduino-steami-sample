// Communication : envoyer et recevoir un texte par radio.
//
// Jumeau du programme MicroPython communication/radio-texte de micropython-steami-sample :
// https://github.com/steamicc/micropython-steami-sample/tree/main/examples/communication/radio-texte
//
// Le même croquis se téléverse sur deux cartes STeaMi ou plus : le bouton A envoie « Bonjour ! »
// et le bouton B envoie « Salut ! » aux cartes du groupe 1. Chaque texte reçu s'affiche dans le
// moniteur série et défile sur l'écran. Une petite icône en haut de l'écran indique chaque
// émission et chaque réception.
//
// Une carte avec ce croquis, une carte en MicroPython et une carte en blocs s'entendent : mêmes
// messages, même groupe.
//
// Matériel : deux cartes STeaMi ou plus, équipées de la pile radio BLE HCI Layer.

#include <STeaMi.h>
#include <SteamiRadio.h>

const uint8_t GROUPE = 1;

SteamiScreen ecran;
SteamiButtons boutons;
SteamiRadio radio;
bool pret = false;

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

  ecran.clear();
  ecran.title("Radio texte");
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
    radio.send("Bonjour !");
  }
  if (boutons.wasPressed(SteamiButton::B)) {
    radio.send("Salut !");
  }
  SteamiRadioMessage recu;
  while (radio.receive(recu)) {
    // Genre 0 : une chaîne seule ; les valeurs nommées (genres 1 à 3) sont ignorées.
    if (recu.kind == 0) {
      Serial.print(recu.sender);
      Serial.print(" : ");
      Serial.println(recu.value);
      ecran.scroll(recu.value);
    }
  }
  delay(10);
}
