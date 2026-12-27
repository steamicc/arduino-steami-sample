// Croquis de la page du wiki « Chien de garde (watchdog) (docs/software/arduino/explorer/avance/watchdog.md) ».

#include <IWatchdog.h>

bool recharge = true;
unsigned long arret;

void setup() {
  Serial.begin(115200);
  if (IWatchdog.isReset(true)) {  // true : efface l'indication pour le prochain démarrage
    Serial.println("Redémarrage par le chien de garde");
  } else {
    Serial.println("Démarrage");
  }
  pinMode(A_BUTTON, INPUT_PULLUP);
  IWatchdog.begin(5000000);  // 5 s, en microsecondes
  Serial.println("Chien de garde lancé (5 s) : appuyer sur A pour ne plus le recharger");
}

void loop() {
  if (recharge) {
    IWatchdog.reload();  // repart pour 5 s
    if (digitalRead(A_BUTTON) == LOW) {
      recharge = false;
      arret = millis();
      Serial.println("A : plus de reload(), redémarrage dans 5 s");
    }
  } else {
    Serial.print("Sans reload() depuis ");
    Serial.print((millis() - arret) / 1000);
    Serial.println(" s");
    delay(1000);
  }
  delay(10);
}
