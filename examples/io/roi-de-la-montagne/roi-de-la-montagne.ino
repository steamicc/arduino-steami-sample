// « Dans l'antre du roi de la montagne » (Edvard Grieg, 1875, domaine public) sur le buzzer.
//
// Jumeau du programme MicroPython io/roi-de-la-montagne de micropython-steami-sample. Comme dans
// l'original, le même air revient de plus en plus vite et de plus en plus haut, jusqu'aux
// accords de la fin, en une quarantaine de secondes.
//
// L'air n'est écrit qu'une fois. Trois tours le répètent, une octave plus haut à chaque fois
// (multiplier une fréquence par 2 monte d'une octave), et chaque phrase raccourcit la croche :
// c'est ce qui donne l'accélération. Le moniteur série (115200 bauds) affiche chaque tour.

// Fréquences des notes, en hertz
const float SI_2 = 123.5, DO_3 = 130.8, DO_D3 = 138.6, RE_3 = 146.8, MI_3 = 164.8;
const float FA_3 = 174.6, FA_D3 = 185, SOL_D3 = 207.7, LA_3 = 220, LA_D3 = 233.1;
const float SI_3 = 246.9, DO_D4 = 277.2, RE_4 = 293.7;

struct Note {
  float frequence;
  uint8_t duree;  // en croches
};

const Note PHRASE_1[] = {
  {SI_2, 1}, {DO_D3, 1}, {RE_3, 1}, {MI_3, 1}, {FA_D3, 1}, {RE_3, 1},
  {FA_D3, 2}, {FA_3, 1}, {DO_D3, 1}, {FA_3, 2}, {MI_3, 1}, {DO_3, 1},
  {MI_3, 2}, {SI_2, 1}, {DO_D3, 1}, {RE_3, 1}, {MI_3, 1}, {FA_D3, 1},
  {RE_3, 1}, {FA_D3, 1}, {SI_3, 1}, {LA_3, 1}, {FA_D3, 1}, {RE_3, 1},
  {FA_D3, 1}, {LA_3, 4},
};

const Note PHRASE_2[] = {
  {FA_D3, 1}, {SOL_D3, 1}, {LA_D3, 1}, {SI_3, 1}, {DO_D4, 1}, {LA_D3, 1},
  {DO_D4, 2}, {RE_4, 1}, {LA_D3, 1}, {RE_4, 2}, {DO_D4, 1}, {LA_D3, 1},
  {DO_D4, 2}, {FA_D3, 1}, {SOL_D3, 1}, {LA_D3, 1}, {SI_3, 1}, {DO_D4, 1},
  {LA_D3, 1}, {DO_D4, 2}, {RE_4, 1}, {LA_D3, 1}, {RE_4, 2}, {DO_D4, 4},
};

const int TOURS = 3;
const float CROCHE_DEBUT = 230;   // durée d'une croche au début, en millisecondes
const float ACCELERATION = 0.87;  // à chaque phrase, la croche dure 87 % de la précédente

template <size_t N>
void jouer(const Note (&notes)[N], int octave, float croche) {
  for (const Note& note : notes) {
    uint32_t temps = note.duree * croche;
    // La note s'arrête un peu avant la fin de son temps, pour se détacher de la suivante
    tone(SPEAKER, note.frequence * octave, temps * 3 / 4);
    delay(temps);
  }
}

void setup() {
  Serial.begin(115200);
  float croche = CROCHE_DEBUT;
  int octave = 2;
  for (int tour = 1; tour <= TOURS; tour++) {
    Serial.print("Tour ");
    Serial.print(tour);
    Serial.print(" : une croche dure ");
    Serial.print((int)croche);
    Serial.println(" ms");
    jouer(PHRASE_1, octave, croche);
    croche *= ACCELERATION;
    jouer(PHRASE_2, octave, croche);
    croche *= ACCELERATION;
    jouer(PHRASE_1, octave, croche);
    croche *= ACCELERATION;
    octave *= 2;
  }
  Serial.println("Les accords de la fin");
  for (int i = 0; i < 3; i++) {
    tone(SPEAKER, SI_3 * 4, 90);
    delay(600);
  }
  tone(SPEAKER, SI_2 * 4, 700);
  delay(800);
  noTone(SPEAKER);
}

void loop() {
}
