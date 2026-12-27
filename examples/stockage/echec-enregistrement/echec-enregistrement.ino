// Croquis de la page du wiki « Zone de configuration (docs/software/arduino/explorer/fichiers/configuration.md) ».

#include <SteamiBoard.h>
#include <SteamiConfig.h>

void setup() {
  Serial.begin(115200);
  Steami.begin();

  SteamiConfig* config = Steami.config();
  if (config == nullptr) {
    Serial.println("Pas de zone de configuration : mettre à jour le DAPLINK");
    return;
  }

  // Une lecture ratée ressemble à une zone vide : relire avant d'écrire, car
  // save() réécrit toute la zone.
  for (int essai = 1; essai <= 3 && config->isEmpty(); essai++) {
    delay(200);
    config->load();
  }
  if (config->isEmpty()) {
    Serial.println("La zone est vide : aucun réglage à garder");
  }

  config->setBoardName("STeaMi-07");
  for (int essai = 1; essai <= 3; essai++) {
    if (config->save()) {
      Serial.println("Enregistré");
      break;
    }
    SteamiConfig::SaveError erreur = config->lastSaveError();
    Serial.print("Échec : ");
    Serial.println(SteamiConfig::saveErrorText(erreur));
    if (!SteamiConfig::saveErrorMayHaveEmptiedZone(erreur)) {
      break;  // la zone n'a pas été touchée : inutile de réessayer
    }
  }
}

void loop() {}
