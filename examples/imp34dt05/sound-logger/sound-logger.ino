// Microphone : le journal sonore dans le fichier du disque USB.
//
// ATTENTION : ce croquis écrit dans la flash externe de la puce DAPLink (le
// fichier utilisateur du disque USB de la carte), et efface ce fichier quand le
// bouton A est tenu enfoncé au démarrage.
//
// Le microphone (IMP34DT05) mesure le son par fenêtres de 1 s. Toutes les
// LOG_PERIOD_S secondes, le croquis ajoute une ligne au fichier utilisateur que
// la puce DAPLink garde dans sa flash externe :
//
//   seconds,leq_db_spl,max_db_spl,peak
//
//   - seconds : le temps depuis le démarrage,
//   - leq_db_spl : le niveau moyen de la période, comme le calcule un sonomètre
//     (la moyenne de l'énergie du son, pas celle des valeurs en dB),
//   - max_db_spl : le niveau de la fenêtre de 1 s la plus forte de la période,
//   - peak : le plus fort échantillon de la période, en unités PCM (32767 =
//     saturation).
//
// Les valeurs en dB SPL sont des estimations tirées de la sensibilité de la
// fiche technique, sans étalonnage : les comparer à un sonomètre et corriger
// avec setLevelOffset() (voir l'exemple SoundLevel).
//
// La puce DAPLink ne garde qu'un fichier utilisateur, partagé avec les autres
// croquis qui enregistrent des mesures : le croquis le nomme SOUND.CSV s'il n'a
// pas encore de nom, et ne l'efface jamais de lui-même. Tenir le bouton A
// pendant le démarrage de la carte pour l'effacer. La LED bleue s'allume
// pendant l'écriture d'une ligne. Débrancher et rebrancher la carte pour voir
// les lignes dans le fichier du disque USB STeaMi, puis l'ouvrir dans un
// tableur pour tracer la courbe.
//
// Ouvrir le moniteur série à 115200 bauds pour suivre les lignes. Le pont
// DAPLink est sur le bus I2C interne de la carte (Steami.wire()). Aucun
// branchement externe.
// Reprend l'exemple SoundLogger de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBoard.h>
#include <SteamiDaplinkBridge.h>
#include <SteamiDaplinkFlash.h>
#include <SteamiIMP34DT05.h>

SteamiIMP34DT05 mic;
SteamiDaplinkBridge bridge(Steami.wire());  // le bus I2C interne de la carte
SteamiDaplinkFlash flash(bridge);

static const uint16_t WINDOW_MS = 1000;   // un niveau par seconde
static const uint16_t LOG_PERIOD_S = 10;  // une ligne CSV toutes les 10 fenêtres
static const int WRITE_LED = LED_BLUE;

// Cumulés sur la période en cours.
float sumMeanSquare = 0.0f;  // somme des carrés du RMS des fenêtres
float maxRms = 0.0f;
uint16_t maxPeak = 0;
uint16_t windows = 0;

void stop(const char* message) {
  Serial.println(message);
  while (true) {
    delay(1000);
  }
}

// L'estimation en dB SPL est la valeur en dBFS décalée d'une constante qui
// dépend du volume et de setLevelOffset() : la prendre d'une fenêtre mesurée.
float toDbSpl(float rms, const SteamiIMP34DT05::LevelResult& reference) {
  float splMinusFs = reference.dbSpl - reference.dbfs;
  return SteamiIMP34DT05::rmsToDbfs(rms) + splMinusFs;
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attendre jusqu'à 2 s un moniteur connecté.
  }

  pinMode(WRITE_LED, OUTPUT);
  digitalWrite(WRITE_LED, LOW);
  pinMode(A_BUTTON, INPUT_PULLUP);

  if (!flash.begin()) {
    stop("Pont DAPLink introuvable.");
  }

  SteamiDaplinkFlash::Filename name;
  if (!flash.getFilename(name)) {
    if (!flash.setFilename("SOUND", "CSV") || !flash.getFilename(name)) {
      stop("Nommage du fichier impossible.");
    }
  }
  Serial.print("Fichier : ");
  Serial.print(name.name);
  Serial.print('.');
  Serial.println(name.ext);

  if (digitalRead(A_BUTTON) == LOW) {
    Serial.println("Bouton A tenu : effacement du fichier...");
    if (!flash.clearFlash()) {
      stop("Effacement du fichier impossible.");
    }
  }

  // Un fichier neuf ou effacé commence par l'en-tête CSV.
  uint8_t first;
  if (flash.read(&first, 1) == 0) {
    flash.writeLine("seconds,leq_db_spl,max_db_spl,peak");
  }

  if (!mic.begin()) {
    stop("Microphone absent : vérifier qu'il s'agit d'une carte STeaMi.");
  }
  mic.setLevelWindowMs(WINDOW_MS);

  Serial.print("Journal du niveau sonore toutes les ");
  Serial.print(LOG_PERIOD_S);
  Serial.println(" s.");
}

void loop() {
  if (!mic.levelReady()) {
    return;  // la fenêtre de 1 s en cours n'est pas finie
  }

  SteamiIMP34DT05::LevelResult level = mic.level();
  if (isnan(level.rms)) {
    return;
  }
  sumMeanSquare += level.rms * level.rms;
  if (level.rms > maxRms) {
    maxRms = level.rms;
  }
  if (level.peak > maxPeak) {
    maxPeak = level.peak;
  }
  windows++;
  if (windows < LOG_PERIOD_S) {
    return;
  }

  float leq = toDbSpl(sqrtf(sumMeanSquare / windows), level);
  float loudest = toDbSpl(maxRms, level);
  uint16_t peak = maxPeak;
  sumMeanSquare = 0.0f;
  maxRms = 0.0f;
  maxPeak = 0;
  windows = 0;

  // Avec la bibliothèque C par défaut (Newlib Nano), snprintf() n'écrit pas les
  // flottants : dtostrf() les met en forme.
  char leqText[12];
  char loudestText[12];
  dtostrf(leq, 1, 1, leqText);
  dtostrf(loudest, 1, 1, loudestText);
  char line[48];
  snprintf(line, sizeof(line), "%lu,%s,%s,%u", millis() / 1000UL, leqText, loudestText,
           static_cast<unsigned>(peak));

  // Environ 6 ms par octet ; le microphone continue de mesurer pendant ce temps.
  digitalWrite(WRITE_LED, HIGH);
  size_t written = flash.writeLine(line);
  digitalWrite(WRITE_LED, LOW);

  if (written == strlen(line) + 1) {
    Serial.println(line);
  } else {
    Serial.println("Écriture impossible (flash pleine ?).");
  }
}
