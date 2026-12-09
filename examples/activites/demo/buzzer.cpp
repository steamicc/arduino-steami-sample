// Sous-menu BUZZER : joue une mélodie sur le haut-parleur, avec un anneau de
// progression autour de l'écran (buzzer.py).
//
// Le son passe par tone() et noTone() du cœur sur SPEAKER, au lieu d'un signal
// carré produit à la main. Corrections : l'original arrêtait la mélodie dès
// que le temps écoulé (pauses et dessin compris) dépassait la somme des durées,
// ce qui coupait les dernières notes ; ici, toutes les notes sont jouées et
// l'anneau avance avec la durée des notes déjà jouées. Il est tracé d'un coup
// par SteamiDisplay::arc() au lieu d'un trait par degré.

#include "demo.h"

struct Note {
  uint16_t freq;  // Hz, 0 pour un silence
  uint16_t ms;
};

static const Note HAPPY_SONG[] = {
    {523, 200}, {659, 200}, {784, 300}, {659, 200},
    {784, 200}, {880, 300}, {0, 100},
    {784, 150}, {880, 150}, {988, 400}, {0, 100},
    {880, 200}, {784, 200}, {659, 300}};

static const Note SAD_SONG[] = {
    {659, 400}, {0, 100}, {587, 300}, {0, 100},
    {523, 500}, {0, 100}, {494, 400},
    {523, 600}, {0, 200}, {440, 300},
    {392, 600}, {0, 200}, {440, 300}};

static const Note EPIC_SONG[] = {
    {440, 100}, {523, 100}, {659, 200}, {784, 200}, {988, 300},
    {880, 100}, {784, 100}, {659, 200}, {0, 100},
    {659, 100}, {784, 100}, {988, 300},
    {1047, 400}, {988, 150}, {880, 150}, {784, 300}};

static const Note PIRATES_SONG[] = {
    {440, 250}, {494, 250}, {523, 250}, {440, 250}, {440, 250}, {494, 250},
    {523, 250}, {440, 250}, {440, 250}, {494, 250}, {523, 250}, {587, 250},
    {523, 250}, {494, 250}, {440, 250}, {392, 250}, {440, 500}, {0, 200},

    {440, 250}, {494, 250}, {523, 250}, {440, 250}, {440, 250}, {494, 250},
    {523, 250}, {440, 250}, {440, 250}, {494, 250}, {523, 250}, {587, 250},
    {523, 250}, {494, 250}, {440, 250}, {392, 250}, {440, 500}, {0, 200},

    {587, 250}, {659, 250}, {698, 250}, {784, 500}, {659, 250}, {698, 250},
    {784, 500}, {698, 250}, {784, 250}, {880, 500}, {784, 250}, {880, 250},
    {988, 500}};

// Sous l'océan (La Petite Sirène) simplifié
static const Note UNDERSEA_SONG[] = {
    {392, 300}, {440, 300}, {494, 300}, {440, 300}, {392, 300},
    {330, 300}, {392, 400}, {0, 100},

    {392, 200}, {440, 200}, {494, 200}, {523, 400},
    {494, 200}, {440, 200}, {392, 200}, {330, 400},

    {330, 300}, {392, 300}, {440, 300}, {494, 300},
    {523, 500}, {494, 250}, {440, 250}, {392, 500}};

static const char* const SOUNDS[] = {"JOYEUX", "TRISTE", "ÉPIQUE", "PIRATES", "OCÉAN", "QUITTER"};
static const int SOUND_COUNT = sizeof SOUNDS / sizeof SOUNDS[0];

// Anneau de 2 px (en unités de 128 px) qui part de 3 h et tourne dans le sens
// des aiguilles d'une montre, comme l'original ; arc() compte ses angles
// depuis midi.
static void drawProgressArc(int cx, int cy, int radius, float percent) {
  int sweep = (int)(360 * percent + 0.5f);
  if (sweep > 0) {
    screen.arc(cx, cy, radius, 90, sweep, STEAMI_WHITE, 2 * k());
  }
}

static void playNote(uint16_t freq, uint16_t ms) {
  if (freq == 0) {
    delay(ms);
    return;
  }
  tone(SPEAKER, freq);
  delay(ms);
  noTone(SPEAKER);
}

static void playSong(const Note* song, size_t count) {
  uint32_t durationTotal = 0;
  for (size_t i = 0; i < count; i++) durationTotal += song[i].ms;
  int cx = screen.centerX();
  int cy = screen.centerY();
  int radius = screen.radius() - u(2);

  uint32_t played = 0;
  for (size_t i = 0; i < count; i++) {
    playNote(song[i].freq, song[i].ms);
    delay(30);

    // Calcul du pourcentage de progression
    played += song[i].ms;
    float percent = (float)played / durationTotal;

    // Dessine la progression circulaire
    drawProgressArc(cx, cy, radius, percent);
    screen.show();
  }
}

#define PLAY(song) playSong(song, sizeof song / sizeof song[0])

static void playSound(int soundIndex) {
  switch (soundIndex) {
    case 0: PLAY(HAPPY_SONG); break;
    case 1: PLAY(SAD_SONG); break;
    case 2: PLAY(EPIC_SONG); break;
    case 3: PLAY(PIRATES_SONG); break;
    case 4: PLAY(UNDERSEA_SONG); break;
  }
}

void buzzerMenu() {
  Serial.println("--- BUZZER ---");
  Serial.println("A/B : naviguer | MENU : choisir");

  int soundsIndex = 0;
  displayMenu("BUZZER", SOUNDS, SOUND_COUNT, soundsIndex);
  for (;;) {
    Serial.print("> ");
    Serial.println(SOUNDS[soundsIndex]);
    SteamiButton btn = waitForButton();

    if (btn == SteamiButton::A) {
      soundsIndex--;
    } else if (btn == SteamiButton::B) {
      soundsIndex++;
    } else if (btn == SteamiButton::MENU) {
      if (soundsIndex == SOUND_COUNT - 1) break;  // QUITTER
      playSound(soundsIndex);
    }
    soundsIndex = wrapIndex(soundsIndex, SOUND_COUNT);
    displayMenu("BUZZER", SOUNDS, SOUND_COUNT, soundsIndex);
  }
}
