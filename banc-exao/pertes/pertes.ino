// Essai : des caractères se perdent-ils sur la console quand une écriture du fichier commence
// pendant l'envoi d'une ligne ? Quatre séries de 60 lignes, dans PERTES.CSV (l'ancien fichier
// est effacé) : « S », l'écriture suit println() ; « A », Serial.flush() attend d'abord la fin
// de l'envoi. Le PC compare les lignes reçues au texte attendu.
#include <SteamiBoard.h>
#include <SteamiDaplinkBridge.h>
#include <SteamiDaplinkFlash.h>

void setup() {
  Serial.begin(115200);
  // Rien n'est écrit avant l'ordre « g » du PC : le 2026-12-30, ce croquis écrivait dès son
  // démarrage, et le DAPLink s'est bloqué pendant que le PC relisait le volume.
  uint32_t dernier = 0;
  while (Serial.read() != 'g') {
    if (millis() - dernier >= 1000) {
      dernier = millis();
      Serial.println("PRET");
    }
  }
  SteamiDaplinkBridge* pont = Steami.daplinkBridge();
  if (pont == nullptr || !pont->hasConfigZone()) {
    Serial.println("ERREUR pont");
    return;
  }
  SteamiDaplinkFlash flash(*pont);
  if (!flash.clearFlash() || !flash.setFilename("PERTES", "CSV")) {
    Serial.println("ERREUR fichier");
    return;
  }
  Serial.println("DEBUT");
  Serial.flush();
  delay(100);
  int refus = 0;
  for (int serie = 0; serie < 4; serie++) {
    const bool attendre = serie % 2 == 1;
    for (int i = 0; i < 60; i++) {
      char ligne[40];
      snprintf(ligne, sizeof(ligne), "%c;%d;%03d;lumiere;oui;300", attendre ? 'A' : 'S', serie, i);
      Serial.println(ligne);
      if (attendre) {
        Serial.flush();
      }
      const size_t n = strlen(ligne);
      ligne[n] = '\n';
      if (flash.write(reinterpret_cast<const uint8_t*>(ligne), n + 1) != n + 1) {
        refus++;
      }
      delay(20);
    }
  }
  Serial.print("FIN ");
  Serial.println(refus);
}

void loop() {}
