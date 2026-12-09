// Jumeau Arduino de l'exemple MicroPython stockage/usb (version en blocs de la page « Stockage » du wiki, docs/software/blocs/stockage.md).
// Efface le fichier MESURES.CSV du disque USB, puis y ajoute la température toutes les 2 secondes (et l'écrit sur la console).

#include <SteamiTemperature.h>
#include <SteamiUsbFile.h>

SteamiUsbFile fichier;
SteamiTemperature temperature;

void setup() {
  Serial.begin(115200);
  fichier.setName("MESURES", "CSV");
  fichier.clear();  // efface le contenu actuel du fichier
}

void loop() {
  String ligne = String(temperature.read());
  fichier.writeLine(ligne.c_str());
  Serial.println(ligne);
  delay(2000);
}
