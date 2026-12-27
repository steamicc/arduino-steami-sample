// Croquis de la page du wiki « Plusieurs tâches à la fois avec millis() (docs/software/arduino/explorer/avance/taches.md) ».

#include <SteamiButtons.h>
#include <SteamiScreen.h>
#include <SteamiTemperature.h>

SteamiScreen ecran;
SteamiTemperature temperature;
SteamiButtons boutons;

unsigned long debut;
unsigned long dernierClignotement;
unsigned long dernierAffichage;
bool ledAllumee = false;
uint32_t appuis = 0;
bool fini = false;

// Tâche 1 : la LED bleue, allumée 100 ms puis éteinte 900 ms.
void clignoter(unsigned long maintenant) {
  unsigned long attente = ledAllumee ? 100 : 900;
  if (maintenant - dernierClignotement >= attente) {
    dernierClignotement = maintenant;
    ledAllumee = !ledAllumee;
    digitalWrite(LED_BLUE, ledAllumee ? HIGH : LOW);
  }
}

// Tâche 2 : la température sur l'écran, toutes les 2 secondes.
void afficher(unsigned long maintenant) {
  if (maintenant - dernierAffichage >= 2000) {
    dernierAffichage = maintenant;
    ecran.clear();
    ecran.title("millis()");
    ecran.value(temperature.read(), "C", SteamiAt::CENTER, "Temp");
    ecran.show();
  }
}

// Tâche 3 : les appuis sur A.
void compter() {
  uint8_t n = boutons.getPresses(SteamiButton::A);  // appuis depuis la lecture précédente
  if (n > 0) {
    appuis += n;
    Serial.print("Appuis sur A : ");
    Serial.println(appuis);
  }
}

void setup() {
  Serial.begin(115200);
  ecran.begin();  // en premier : l'image de l'écran
  temperature.begin();
  boutons.begin();
  pinMode(LED_BLUE, OUTPUT);
  debut = millis();
  dernierClignotement = debut;
  dernierAffichage = debut - 2000;  // premier affichage tout de suite
}

void loop() {
  if (fini) {
    return;
  }
  unsigned long maintenant = millis();
  clignoter(maintenant);
  afficher(maintenant);
  compter();
  if (maintenant - debut >= 30000) {  // fin du programme après 30 s
    digitalWrite(LED_BLUE, LOW);
    fini = true;
    Serial.println("Fin");
  }
}
