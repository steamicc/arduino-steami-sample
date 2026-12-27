// Croquis de la page du wiki « Zone de configuration (docs/software/arduino/explorer/fichiers/configuration.md) ».

#include <SteamiBoard.h>
#include <SteamiConfig.h>

void setup() {
  Serial.begin(115200);
  Steami.begin();  // reconnaît la release, au besoin par la zone de configuration

  SteamiConfig* config = Steami.config();
  if (config == nullptr) {
    Serial.println("Pas de zone de configuration : mettre à jour le DAPLINK");
    return;
  }

  String nom;
  if (config->boardName(nom)) {
    Serial.print("Nom de la carte : ");
    Serial.println(nom);
  } else {
    Serial.println("Nom de la carte : (aucun)");
  }

  int32_t revision;
  if (config->boardRevision(revision)) {
    Serial.print("Code de révision : ");
    Serial.println(revision);
  } else {
    Serial.println("Code de révision : (aucun)");
  }

  Serial.print("Release : ");
  Serial.print(Steami.releaseName());
  Serial.print(" - trouvée par : ");
  if (Steami.origin() == SteamiOrigin::CONFIG) {
    Serial.println("config");
  } else if (Steami.origin() == SteamiOrigin::PROBE) {
    Serial.println("probe");
  } else if (Steami.origin() == SteamiOrigin::NONE) {
    Serial.println("inconnue");
  } else {
    Serial.println("forcée");
  }
}

void loop() {}
