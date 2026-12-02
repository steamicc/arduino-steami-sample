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

  int32_t avant;
  if (config->boardRevision(avant)) {
    Serial.print("Avant : ");
    Serial.println(avant);
  }
  config->setBoardRevision(131);  // V1c de série
  config->setBoardName("STeaMi-07");
  if (config->save()) {  // réécrit toute la zone
    Serial.println("Enregistré");
  } else {
    Serial.print("Échec : ");
    Serial.println(SteamiConfig::saveErrorText(config->lastSaveError()));
  }
}

void loop() {}
