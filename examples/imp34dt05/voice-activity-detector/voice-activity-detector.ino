// Microphone : la détection d'activité vocale.
//
// La LED verte s'allume tant que quelqu'un parle. Le croquis lit les
// échantillons du microphone (IMP34DT05, 16 kHz) par trames de 20 ms et
// distingue la voix du silence avec trois règles simples :
//   - assez fort : la trame dépasse de MARGIN_DB le bruit de fond, dont le
//     croquis suit le niveau (et elle dépasse MIN_VOICE_DBFS) ;
//   - proche d'une voix : peu de passages par zéro. Les sons voisés (les
//     voyelles) portent l'essentiel de leur énergie sous 1 kHz, alors qu'un
//     souffle ou un froissement passent par zéro bien plus souvent ;
//   - assez long : ATTACK_FRAMES trames de voix de suite (80 ms), pour qu'un
//     claquement ou un coup ne compte pas.
// La LED reste allumée HANGOVER_MS après la dernière trame de voix, pour passer
// les courtes pauses entre les mots.
//
// Le moniteur série (115200 bauds) écrit chaque début et chaque fin de parole,
// et deux fois par seconde le niveau, le bruit de fond et le taux de passages
// par zéro : s'en servir pour régler les constantes selon la pièce.
//
// Le microphone est lu par l'interface PDM de la carte, sans bus I2C. Aucun
// branchement externe.
// Reprend l'exemple VoiceActivityDetector de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiIMP34DT05.h>

SteamiIMP34DT05 mic;

static const int VOICE_LED = LED_GREEN;

static const size_t FRAME_SAMPLES = 320;       // 20 ms à 16 kHz
static const float MARGIN_DB = 10.0f;          // niveau de la trame au-dessus du fond
static const float MIN_VOICE_DBFS = -55.0f;    // les trames plus faibles ne sont jamais de la voix
static const float MAX_CROSSING_RATE = 0.25f;  // passages par zéro par échantillon
static const uint8_t ATTACK_FRAMES = 4;        // 80 ms de voix avant que la LED s'allume
static const uint32_t HANGOVER_MS = 400;       // la LED reste allumée pendant les courtes pauses
static const uint8_t REPORT_FRAMES = 25;       // une ligne d'état toutes les 500 ms

// Le niveau de fond descend vite quand la pièce devient plus calme, monte
// lentement quand elle devient plus bruyante, et encore plus lentement pendant
// les trames de voix : un long discours n'est pas pris pour du bruit de fond,
// alors qu'un nouveau bruit continu (un ventilateur) finit par y entrer.
static const float FLOOR_DOWN = 0.2f;
static const float FLOOR_UP = 0.01f;         // about 2 s
static const float FLOOR_UP_VOICE = 0.001f;  // about 20 s

int16_t frame[FRAME_SAMPLES];
size_t filled = 0;

float background = NAN;  // dBFS
uint8_t voiceRun = 0;    // trames de voix de suite
bool speaking = false;
uint32_t speechStartMs = 0;
uint32_t lastVoiceMs = 0;
uint8_t framesSinceReport = 0;

// Part des échantillons consécutifs dont le signe change (une sinusoïde de f Hz
// donne 2 * f / 16000).
float zeroCrossingRate(const int16_t* samples, size_t count) {
  size_t crossings = 0;
  for (size_t i = 1; i < count; i++) {
    if ((samples[i - 1] < 0) != (samples[i] < 0)) {
      crossings++;
    }
  }
  return static_cast<float>(crossings) / static_cast<float>(count - 1);
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attendre jusqu'à 2 s un moniteur connecté.
  }

  pinMode(VOICE_LED, OUTPUT);
  digitalWrite(VOICE_LED, LOW);

  if (!mic.begin()) {
    Serial.println("Microphone absent : vérifier qu'il s'agit d'une carte STeaMi.");
    while (true) {
      delay(1000);
    }
  }

  Serial.println("Parler près de la carte.");
}

void loop() {
  // Le pilote garde 64 ms d'échantillons : les lire assez souvent.
  filled += mic.read(frame + filled, FRAME_SAMPLES - filled);
  if (filled < FRAME_SAMPLES) {
    return;
  }
  filled = 0;

  float dbfs = SteamiIMP34DT05::rmsToDbfs(SteamiIMP34DT05::computeRms(frame, FRAME_SAMPLES));
  float crossingRate = zeroCrossingRate(frame, FRAME_SAMPLES);
  uint32_t now = millis();

  if (isnan(background)) {
    background = dbfs;  // première trame
  }

  bool loud = dbfs >= background + MARGIN_DB && dbfs >= MIN_VOICE_DBFS;
  bool voiced = crossingRate <= MAX_CROSSING_RATE;
  bool voiceFrame = loud && voiced;

  // Suivre le bruit de fond.
  if (dbfs < background) {
    background += FLOOR_DOWN * (dbfs - background);
  } else {
    background += (voiceFrame ? FLOOR_UP_VOICE : FLOOR_UP) * (dbfs - background);
  }

  if (voiceFrame) {
    if (voiceRun < ATTACK_FRAMES) {
      voiceRun++;
    }
    if (voiceRun >= ATTACK_FRAMES) {
      lastVoiceMs = now;
      if (!speaking) {
        speaking = true;
        speechStartMs = now;
        digitalWrite(VOICE_LED, HIGH);
        Serial.println("Voix");
      }
    }
  } else {
    voiceRun = 0;
  }

  if (speaking && now - lastVoiceMs >= HANGOVER_MS) {
    speaking = false;
    digitalWrite(VOICE_LED, LOW);
    Serial.print("Silence (parole de ");
    Serial.print(lastVoiceMs - speechStartMs);
    Serial.println(" ms)");
  }

  if (++framesSinceReport >= REPORT_FRAMES) {
    framesSinceReport = 0;
    Serial.print("  niveau ");
    Serial.print(dbfs, 1);
    Serial.print(" dBFS  fond ");
    Serial.print(background, 1);
    Serial.print(" dBFS  passages par zéro ");
    Serial.println(crossingRate, 2);
  }
}
