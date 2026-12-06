// Activité « Accordeur », portée du programme MicroPython activites/tuner :
// https://github.com/steamicc/micropython-steami-sample/blob/v1.0.0/examples/activites/tuner/main.py
//
// frequency() enregistre 512 échantillons (32 ms) et trouve leur fréquence
// la plus forte avec une FFT. Le croquis la convertit en la note la plus
// proche de la gamme tempérée (la 4 = A4 = 440 Hz) et en écart en cents
// (100 cents = un demi-ton). Siffler, chanter ou jouer une note près de la
// carte. Moniteur série à 115200 bauds.
//
// Sous MIN_DB dB SPL, frequency() rend NAN : la fréquence la plus forte d'un
// son faible n'est que du bruit, et l'écran montre « -- ». Dans une pièce un peu bruyante
// (environ 52 dB SPL), le bruit passe ce seuil et sa composante la plus forte est un
// grondement grave, de 20 à 100 Hz : le croquis ignore toute fréquence sous MIN_HZ (100 Hz)
// et affiche « -- ». Le choix de 100 Hz : la fenêtre de 512 échantillons à 16 kHz donne des
// cases de 31 Hz, soit presque une quarte à 100 Hz, donc aucune note plus grave ne se lit
// juste ; les voix et les instruments courants (sifflet, flûte, ukulélé, guitare à partir de
// la corde de la, 110 Hz) restent au-dessus. Le mi grave de la guitare (82 Hz) n'est donc pas
// affiché.

#include <SteamiScreen.h>
#include <SteamiMicrophone.h>
#include <math.h>

const float MIN_DB = 50;       // dB SPL : les sons plus faibles ne sont pas mesurés
const float MIN_HZ = 100;      // Hz : le grondement d'une pièce passe MIN_DB, mais pas cette limite
const float A4_HZ = 440.0f;
const long IN_TUNE_CENTS = 5;  // la note passe au vert dans cet écart
const uint32_t PERIOD_MS = 100;

const char* const NOTE_NAMES[12] = {"C", "C#", "D", "D#", "E", "F",
                                    "F#", "G", "G#", "A", "A#", "B"};

SteamiScreen ecran;
SteamiMicrophone micro;

// Écrit dans name le nom de la note la plus proche de hz, avec son octave
// (« A4 »), et rend l'écart en cents.
long noteOf(float hz, char* name, size_t size) {
  // Numéro de note MIDI : 69 pour A4, une unité par demi-ton.
  float midi = 69 + 12 * log2f(hz / A4_HZ);
  long nearest = lroundf(midi);
  long cents = lroundf((midi - nearest) * 100);
  long index = ((nearest % 12) + 12) % 12;  // modulo positif, comme en Python
  long octave = (nearest - index) / 12 - 1;  // division entière vers le bas
  snprintf(name, size, "%s%ld", NOTE_NAMES[index], octave);
  return cents;
}

void draw(float hz) {
  ecran.clear();
  ecran.title("TUNER");
  if (hz > 0) {                      // faux pour NAN
    char name[8];
    long cents = noteOf(hz, name, sizeof(name));
    SteamiRgb color = labs(cents) <= IN_TUNE_CENTS ? STEAMI_GREEN : STEAMI_YELLOW;
    ecran.value(name, nullptr, color);
    // Les dixièmes en entier : snprintf ne sait pas écrire les float ici.
    long tenths = lroundf(hz * 10);
    char ligne1[16];
    char ligne2[16];
    snprintf(ligne1, sizeof(ligne1), "%ld.%ld Hz", tenths / 10, tenths % 10);
    snprintf(ligne2, sizeof(ligne2), "%+ld cents", cents);
    ecran.subtitle(ligne1, ligne2);
  } else {
    ecran.value("--", nullptr, STEAMI_GRAY);
    ecran.subtitle("Play a note");
  }
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  // L'écran d'abord : son image demande un grand bloc de mémoire.
  ecran.begin();

  if (!micro.begin()) {
    Serial.print("No microphone: ");
    Serial.println(micro.error());
    ecran.clear();
    ecran.title("TUNER");
    ecran.subtitle("No microphone", micro.error());
    ecran.show();
    while (true) {
      delay(1000);
    }
  }

  Serial.println("Make a sound: whistle, sing or play a note.");
}

void loop() {
  float hz = micro.frequency(MIN_DB);
  if (!(hz >= MIN_HZ)) {  // NAN, ou un grondement sous la plus basse note lisible
    hz = NAN;
  }
  if (hz > 0) {
    char name[8];
    long cents = noteOf(hz, name, sizeof(name));
    char ecart[16];
    snprintf(ecart, sizeof(ecart), "%+ld", cents);
    Serial.print(hz, 1);
    Serial.print(" Hz  ");
    Serial.print(name);
    Serial.print(" ");
    Serial.print(ecart);
    Serial.println(" cents");
  }
  draw(hz);
  delay(PERIOD_MS);
}
