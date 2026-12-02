// Croquis de la page du wiki « Stockage (docs/software/arduino/stockage.md) ».

#include <SteamiBoard.h>
#include <SteamiConfig.h>

void setup() {
  Serial.begin(115200);
  Steami.begin();

  SteamiConfig* config = Steami.loadConfig();
  if (config == nullptr) {
    Serial.println("Pas de zone de configuration : mettre à jour le DAPLINK");
    return;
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
