// Activité « Auto-test du buzzer », portée du programme MicroPython activites/buzzer-self-test :
// https://github.com/steamicc/micropython-steami-sample/blob/v1.0.0/examples/activites/buzzer-self-test/main.py
//
// La carte écoute son propre buzzer. Le croquis joue 2000, 3000 et 4000 Hz
// avec tone(), et pour chaque son mesure la fréquence la plus forte entendue
// par le microphone, à côté du buzzer sur la carte. Un son réussit quand la
// fréquence mesurée est à 2 % près de celle jouée. Cela vérifie que le
// buzzer et le microphone marchent, et montre comment on mesure une
// fréquence.
//
// Les sons restent entre 2000 et 4000 Hz, la plage utile du buzzer : c'est
// un petit piézo qui résonne vers 3 kHz. Pour un son plus grave, une de ses
// harmoniques sort plus fort que le son lui-même (1000 Hz s'entend à
// 3000 Hz). Quand la fréquence mesurée est un multiple de celle jouée, le
// croquis dit quelle harmonique il a entendue.
//
// Tolérance de 2 % au lieu de 1 % en MicroPython : avec le cœur STM32duino,
// l'horloge du microphone vient de l'oscillateur interne 16 MHz (précis à
// environ 1 %), et non du quartz de la carte.
//
// Le test tourne une fois ; RESET le relance. Moniteur série à 115200 bauds.

#include <SteamiScreen.h>
#include <SteamiMicrophone.h>
#include <math.h>

const uint16_t TONES_HZ[] = {2000, 3000, 4000};
const int TONE_COUNT = sizeof(TONES_HZ) / sizeof(TONES_HZ[0]);
const float TOLERANCE = 0.02f;  // 2 %
const int MEASURES = 3;         // par son, la médiane est gardée
const uint32_t SETTLE_MS = 100;  // laisse le son s'installer avant de mesurer
const uint32_t SILENCE_MS = 150;  // entre deux sons
const uint16_t WINDOW_MS = 50;  // fenêtre du niveau, pour les dB SPL écrits avec chaque son

SteamiScreen ecran;
SteamiMicrophone micro;

void show(const char* l1, const char* l2 = nullptr, const char* text = nullptr,
          SteamiRgb color = STEAMI_WHITE, const char* unit = nullptr) {
  ecran.clear();
  ecran.title("TEST BUZZER");
  if (text != nullptr) {
    ecran.value(text, unit, color);
  }
  ecran.subtitle(l1, l2);
  ecran.show();
}

// Médiane des mesures qui ne sont pas NAN ; NAN quand il n'y en a aucune.
float median(const float* values, int n) {
  float ordered[MEASURES];
  int count = 0;
  for (int i = 0; i < n; i++) {
    if (!isnan(values[i])) {
      // Tri par insertion : peu de valeurs.
      int j = count++;
      while (j > 0 && ordered[j - 1] > values[i]) {
        ordered[j] = ordered[j - 1];
        j--;
      }
      ordered[j] = values[i];
    }
  }
  if (count == 0) {
    return NAN;
  }
  return ordered[count / 2];
}

// Le numéro d'harmonique (2, 3...) quand heard est un multiple de played, sinon 0.
long heardHarmonic(float played, float heard) {
  if (!(heard > 0)) {                // NAN
    return 0;
  }
  long n = lroundf(heard / played);
  if (n >= 2 && fabsf(heard - n * played) <= TOLERANCE * n * played) {
    return n;
  }
  return 0;
}

// Joue un son, le mesure, écrit le résultat et rend true quand il réussit.
bool testTone(uint16_t played) {
  char texte[8];
  snprintf(texte, sizeof(texte), "%u", (unsigned)played);
  show("Son joué", nullptr, texte, STEAMI_WHITE, "Hz");
  tone(SPEAKER, played);
  delay(SETTLE_MS);
  float measures[MEASURES];
  for (int i = 0; i < MEASURES; i++) {
    measures[i] = micro.frequency();
  }
  float db = micro.read();
  noTone(SPEAKER);

  float heard = median(measures, MEASURES);  // NAN quand chaque mesure était trop faible
  bool ok = fabsf(heard - played) <= TOLERANCE * played;  // faux pour NAN
  char verdict[32];
  if (ok) {
    snprintf(verdict, sizeof(verdict), "OK");
  } else if (isnan(heard)) {
    snprintf(verdict, sizeof(verdict), "ÉCHEC (trop faible)");
  } else {
    long n = heardHarmonic(played, heard);
    if (n) {
      snprintf(verdict, sizeof(verdict), "ÉCHEC (harmonique x%ld)", n);
    } else {
      snprintf(verdict, sizeof(verdict), "ÉCHEC");
    }
  }
  Serial.print("Joué ");
  Serial.print(played);
  Serial.print(" Hz, entendu ");
  Serial.print(heard, 1);
  Serial.print(" Hz (");
  Serial.print(db, 0);
  Serial.print(" dB SPL) : ");
  Serial.println(verdict);
  delay(SILENCE_MS);
  return ok;
}

void setup() {
  Serial.begin(115200);
  // L'écran d'abord : son image demande un grand bloc de mémoire.
  ecran.begin();

  if (!micro.begin()) {
    Serial.print("Pas de microphone : ");
    Serial.println(micro.error());
    show("Pas de micro", micro.error());
    return;
  }

  micro.setWindow(WINDOW_MS);
  delay(200);
  Serial.print("Niveau de fond : ");
  Serial.print(micro.read(), 1);
  Serial.println(" dB SPL");

  int passed = 0;
  for (int i = 0; i < TONE_COUNT; i++) {
    if (testTone(TONES_HZ[i])) {
      passed++;
    }
  }

  bool all = passed == TONE_COUNT;
  Serial.print("Bilan : ");
  Serial.print(passed);
  Serial.print("/");
  Serial.print(TONE_COUNT);
  Serial.print(" sons reconnus - AUTO-TEST ");
  Serial.println(all ? "RÉUSSI" : "ÉCHOUÉ");
  char ligne[16];
  snprintf(ligne, sizeof(ligne), "%d/%d sons", passed, TONE_COUNT);
  if (all) {
    show(ligne, "RESET : refaire", "OK", STEAMI_GREEN);
  } else {
    show(ligne, "RESET : refaire", "ÉCHEC", STEAMI_RED);
  }
}

void loop() {
  // Rien : le test ne tourne qu'une fois, RESET le relance.
}
