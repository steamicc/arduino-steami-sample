// Activité « Accordeur », portée du programme MicroPython activites/tuner :
// https://github.com/steamicc/micropython-steami-sample/blob/v1.0.0/examples/activites/tuner/main.py
//
// frequency() enregistre 512 échantillons (32 ms) et trouve leur fréquence
// la plus forte avec une FFT. Le croquis la convertit en la note la plus
// proche de la gamme tempérée (la 4 = A4 = 440 Hz) et en écart en cents
// (100 cents = un demi-ton). Siffler, chanter ou jouer une note près de la
// carte. Moniteur série à 115200 bauds.
//
// Sous MIN_DB (60 dB SPL, estimation sans étalonnage), frequency() rend NAN : la fréquence
// la plus forte d'un son faible n'est que du bruit, et l'écran montre « -- ». Dans une pièce
// un peu bruyante (environ 52 dB SPL), le bruit de fond a une composante la plus forte grave
// et instable, entre 20 et 120 Hz : à 50 dB SPL, environ 15 % des mesures affichaient une
// fausse note de G2 à B2. Trois protections, qui n'enlèvent pas tout : une pièce plus
// bruyante peut encore produire des fausses notes.
//   MIN_DB     60 dB SPL : au-dessus du bruit d'une pièce calme ; une voix, un sifflement ou
//              le haut-parleur d'un PC (84 dB SPL mesurés) passent largement.
//   MIN_HZ     100 Hz : la fenêtre de 512 échantillons à 16 kHz donne des cases de 31 Hz,
//              soit presque une quarte à 100 Hz, donc aucune note plus grave ne se lit juste ;
//              les voix et les instruments courants (sifflet, flûte, ukulélé, guitare à
//              partir de la corde de la, 110 Hz) restent au-dessus. Le mi grave de la
//              guitare (82 Hz) n'est donc pas affiché.
//   Stabilité  une note n'est affichée que si deux mesures consécutives donnent la même note
//              (même nom et même octave) ; sinon l'écran montre « -- ». L'écart en cents est
//              celui de la dernière mesure. La stabilité ajoute une mesure de retard (32 ms).

#include <SteamiScreen.h>
#include <SteamiMicrophone.h>
#include <math.h>

const float MIN_DB = 60;       // dB SPL : les sons plus faibles ne sont pas mesurés
const float MIN_HZ = 100;      // Hz : cases FFT de 31 Hz, une note plus grave ne se lit pas juste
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

// Une note stable (name, cents), ou « -- » quand name est vide.
void draw(float hz, const char* name, long cents) {
  ecran.clear();
  ecran.title("ACCORDEUR");
  if (name[0] != '\0') {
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
    ecran.subtitle("Jouer une note");
  }
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  // L'écran d'abord : son image demande un grand bloc de mémoire.
  ecran.begin();

  if (!micro.begin()) {
    Serial.print("Pas de microphone : ");
    Serial.println(micro.error());
    ecran.clear();
    ecran.title("ACCORDEUR");
    ecran.subtitle("Pas de micro", micro.error());
    ecran.show();
    while (true) {
      delay(1000);
    }
  }

  Serial.println("Faire un son : siffler, chanter ou jouer une note.");
}

void loop() {
  static char precedente[8] = "";  // la note de la mesure d'avant, vide si elle n'en donnait pas
  float hz = micro.frequency(MIN_DB);
  char name[8] = "";
  long cents = 0;
  if (hz >= MIN_HZ) {  // faux pour NAN et pour un grondement sous la plus basse note lisible
    cents = noteOf(hz, name, sizeof(name));
  }
  // Stable : la même note (nom et octave) que la mesure d'avant.
  const bool stable = name[0] != '\0' && strcmp(name, precedente) == 0;
  if (stable) {
    char ecart[16];
    snprintf(ecart, sizeof(ecart), "%+ld", cents);
    Serial.print(hz, 1);
    Serial.print(" Hz  ");
    Serial.print(name);
    Serial.print(" ");
    Serial.print(ecart);
    Serial.println(" cents");
  }
  draw(hz, stable ? name : "", cents);
  strcpy(precedente, name);
  delay(PERIOD_MS);
}
