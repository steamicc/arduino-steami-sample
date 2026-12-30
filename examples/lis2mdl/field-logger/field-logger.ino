// Journal du champ magnétique : écrit le champ X, Y, Z, son intensité |B| et la température
// pendant 60 s, une ligne CSV par seconde, sur le moniteur série et dans le fichier LIS2MDL.CSV du
// disque USB de la STeaMi :
//
//   secondes,x_ut,y_ut,z_ut,norme_ut,temperature_c
//
// La puce DAPLink garde un seul fichier utilisateur dans sa flash externe : chaque lancement ajoute
// une ligne d'en-tête et ses lignes, les secondes repartant de 0. Mettre ERASE_FLASH_ON_START à
// true pour repartir d'un fichier vide (DESTRUCTIF : effacer une flash pleine prend environ 20 s).
// Débrancher puis rebrancher la carte pour voir les nouvelles lignes du fichier, puis l'ouvrir dans
// un tableur.
//
// Le LIS2MDL et la puce DAPLink sont tous deux sur le bus I2C interne de la carte, Steami.wire().
// Reprend l'exemple FieldLogger de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiDaplinkBridge.h>
#include <SteamiDaplinkFlash.h>
#include <SteamiLIS2MDL.h>

static constexpr bool ERASE_FLASH_ON_START = false;
static constexpr uint32_t LOG_DURATION_S = 60;
static constexpr uint32_t SAMPLE_PERIOD_MS = 1000;

SteamiLIS2MDL magnetometer(Steami.wire());  // le bus I2C interne de la carte
SteamiDaplinkBridge bridge(Steami.wire());  // même bus
SteamiDaplinkFlash flash(bridge);

static uint32_t startMs = 0;
static bool logging = true;

static void stop(const char* message) {
  Serial.println(message);
  while (true) {
    delay(1000);
  }
}

// Écrit la ligne et l'ajoute au fichier.
static void logLine(const char* line) {
  Serial.println(line);
  // Le DAPLink fait aussi passer la console, et peut perdre des caractères pendant une
  // écriture du fichier : attendre la fin de l'envoi.
  Serial.flush();
  if (flash.writeLine(line) != strlen(line) + 1) {
    Serial.println("Écriture impossible (flash pleine ?).");
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
  }

  if (!magnetometer.begin()) {
    stop("LIS2MDL non détecté. Vérifier le bus I2C interne.");
  }
  if (!flash.begin()) {
    stop("Pont DAPLink introuvable.");
  }

  if (ERASE_FLASH_ON_START) {
    if (!flash.clearFlash()) {
      stop("Effacement de la flash impossible.");
    }
    Serial.println("Flash effacée.");
  }
  if (!flash.setFilename("LIS2MDL", "CSV")) {
    stop("Nommage du fichier impossible.");
  }

  startMs = millis();
  logLine("secondes,x_ut,y_ut,z_ut,norme_ut,temperature_c");
}

void loop() {
  if (!logging) {
    return;
  }

  uint32_t elapsedS = (millis() - startMs) / 1000UL;
  MagneticFieldUt field = magnetometer.magneticFieldUt();
  float magnitude = sqrtf(field.x * field.x + field.y * field.y + field.z * field.z);
  float temperatureC = magnetometer.temperature();

  // Avec la bibliothèque C par défaut (Newlib Nano), snprintf() n'écrit pas les flottants :
  // dtostrf() les met en forme.
  char x[12];
  char y[12];
  char z[12];
  char b[12];
  char t[12];
  dtostrf(field.x, 1, 2, x);
  dtostrf(field.y, 1, 2, y);
  dtostrf(field.z, 1, 2, z);
  dtostrf(magnitude, 1, 2, b);
  dtostrf(temperatureC, 1, 2, t);

  char line[80];
  snprintf(line, sizeof(line), "%lu,%s,%s,%s,%s,%s", static_cast<unsigned long>(elapsedS), x, y, z,
           b, t);
  logLine(line);

  if (elapsedS >= LOG_DURATION_S) {
    logging = false;
    Serial.println();
    Serial.println("Enregistrement terminé.");
    Serial.println("Le fichier CSV est disponible sur le disque USB du DAPLink.");
    return;
  }

  delay(SAMPLE_PERIOD_MS);
}
