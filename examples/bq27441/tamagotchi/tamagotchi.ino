// Jauge de batterie : le Tamagotchi de la batterie.
//
// Une créature vieillit avec la vraie charge de la batterie et demande, de
// temps en temps, à manger ou à jouer. Chaque manche : la créature attend une
// seconde, puis dit ce qu'il lui faut (« Je m'ennuie » ou « J'ai faim ») avec un
// sprite triste ou affamé et un son. Choisir la réponse dans le menu avec le
// D-PAD en moins de 5 secondes : la bonne (« jouer » quand elle s'ennuie,
// « manger » quand elle a faim) montre un sprite content et joue le son de
// réussite ; une mauvaise réponse, ou aucune, montre un sprite en colère et
// joue le son d'échec.
//
// La créature a trois stades de croissance, et grandit à mesure que la batterie
// se vide : 70 % ou plus, de 40 % à moins de 70 %, sous 40 %. Au début d'une
// manche, la mélodie d'évolution joue à chaque changement de stade, aussi quand
// il redescend parce que la batterie se charge. Quand la batterie tombe sous
// 10 %, la mélodie d'évolution joue une dernière fois et la partie est finie.
//
// Commandes :
//     UP / DOWN  -> se déplacer dans le menu d'actions
//     LEFT       -> valider la sélection
//
// Le même croquis tourne sur toutes les révisions : V1a et V1b ont un écran de
// 128 px à 16 niveaux de gris, V1c un écran couleur de 240 px. La disposition
// est donnée en unités de 128 px et mise à l'échelle par units() ; chaque pixel
// de sprite est un carré de scale * pixelFactor() px (1 sur 128 px, 2 sur
// 240 px).
//
// screen.begin() vient en premier dans setup() : l'image de la V1c fait
// 115 200 octets d'un seul bloc, plus facile à obtenir tant que la mémoire est
// libre. La jauge BQ27441 et le MCP23009E (D-PAD) sont sur le bus I2C interne
// de la carte ; les deux pilotes utilisent ce bus, Steami.wire(). Aucun
// branchement externe.
//
// Si le BQ27441 ne répond pas, l'écran et le moniteur série (115200 bauds)
// le disent et le croquis s'arrête.
// Reprend l'exemple tamagotchi de la bibliothèque STeaMi (arduino-steami-lib).

#include <Arduino.h>
#include <STeaMi.h>
#include <SteamiBQ27441.h>
#include <SteamiBoard.h>
#include <SteamiMCP23009E.h>
#include <SteamiScreen.h>
#include <string.h>

SteamiScreen screen;
SteamiBQ27441 fuelGauge(Steami.wire());  // le bus I2C interne de la carte
// Sans broche d'interruption : INT_EXPANDER (PB0) partage la ligne EXTI 0 avec MENU_BUTTON (PA0).
SteamiMCP23009E expander(Steami.wire(), RST_EXPANDER, MCP23009_I2C_ADDR);

// SPEAKER est exportée par la variante STeaMi.
constexpr int BUZZER_PIN = SPEAKER;

// --- Réglages du jeu ---

constexpr uint32_t IDLE_DISPLAY_MS = 1000;
constexpr uint32_t RESPONSE_TIMEOUT_MS = 5000;
constexpr uint32_t RESULT_DISPLAY_MS = 1000;
constexpr uint8_t GAME_OVER_PERCENT = 10;

// Lignes, en unités de 128 px (mises à l'échelle avec units())
constexpr int16_t CHARGE_Y = 10;
constexpr int16_t NEED_Y = 20;
constexpr int16_t SPRITE_Y = 64;  // centre de la créature
constexpr int16_t ITEM_Y = 100;
constexpr int16_t ITEM_SPACING = 14;

// --- D-PAD ---

enum class Button { NONE, UP, DOWN, LEFT, RIGHT };

struct DpadButton {
  uint8_t pin;
  Button button;
};

constexpr DpadButton BUTTONS[] = {
  {MCP23009_BTN_UP, Button::UP},
  {MCP23009_BTN_DOWN, Button::DOWN},
  {MCP23009_BTN_LEFT, Button::LEFT},
  {MCP23009_BTN_RIGHT, Button::RIGHT},
};

// --- Menu et besoins ---

enum Action { FOOD, PLAY, ACTION_COUNT };
const char* const ACTION_LABELS[ACTION_COUNT] = {"manger", "jouer"};

enum Need { BORED, HUNGRY, NEED_COUNT };
const char* const NEED_TEXTS[NEED_COUNT] = {"Je m'ennuie", "J'ai faim"};

// --- Sprites : une chaîne par ligne, '#' pour un pixel allumé ---

constexpr size_t SPRITE_ROWS = 15;

// Une ligne par ligne de texte, pour que les sprites se lisent comme des
// images : le formatage est coupé jusqu'à la fin des sprites.
// clang-format off

const char* const SPRITE_BASE[SPRITE_ROWS] = {
  "..##.....##..",
  ".####...####.",
  ".###########.",
  ".##.......##.",
  ".#..#...#..#.",
  "#....###....#",
  "#...........#",
  ".#.........#.",
  "#..#.....#.#.",
  ".##......###.",
  ".#.........#.",
  "..#.......#..",
  "...#.###.#...",
  "...#.#.#.#...",
  "....#...#....",
};

const char* const SPRITE_HUNGRY[SPRITE_ROWS] = {
  "..##.....##..",
  ".####...####.",
  ".###########.",
  ".##.......##.",
  ".#..#...#..#.",
  "#....###....#",
  "#....###....#",
  ".#...###...#.",
  "#..#.....#.#.",
  ".##......###.",
  ".#.........#.",
  "..#.......#..",
  "...#.###.#...",
  "...#.#.#.#...",
  "....#...#....",
};

const char* const SPRITE_SAD[SPRITE_ROWS] = {
  "..##.....##..",
  ".####...####.",
  ".###########.",
  ".##.......##.",
  ".#.##...##.#.",
  "#.....#.....#",
  "#....#.#....#",
  ".#.........#.",
  "#..#.....#.#.",
  ".##......###.",
  ".#.........#.",
  "..#.......#..",
  "...#.###.#...",
  "...#.#.#.#...",
  "....#...#....",
};

const char* const SPRITE_HAPPY[SPRITE_ROWS] = {
  "..##.....##..",
  ".####...####.",
  ".###########.",
  ".##.......##.",
  ".#..#...#..#.",
  "#..#.#.#.#..#",
  "#...........#",
  ".#...###...#.",
  "#..#.....#.#.",
  ".##......###.",
  ".#.........#.",
  "..#.......#..",
  "...#.###.#...",
  "...#.#.#.#...",
  "....#...#....",
};

const char* const SPRITE_ANGRY[SPRITE_ROWS] = {
  "..##.....##..",
  ".####...####.",
  ".###########.",
  ".##.......##.",
  ".#.#.....#.#.",
  "#...#...#...#",
  "#.....#.....#",
  ".#...#.#...#.",
  "#..#.....#.#.",
  ".##......###.",
  ".#.........#.",
  "..#.......#..",
  "...#.###.#...",
  "...#.#.#.#...",
  "....#...#....",
};

const char* const SPRITE_DEAD[SPRITE_ROWS] = {
  "......######.....",
  "....##......##...",
  "...#..........#..",
  "..#............#.",
  "..#........#.#.#.",
  ".#..##.....#.#..#",
  ".#.#..#.........#",
  ".#.#......#.#.#.#",
  "#...#.....#####.#",
  "#.........#####.#",
  "#........#####.#.",
  ".#.......#.#.#.#.",
  "..###.........#..",
  ".....##....###...",
  ".......####......",
};
// clang-format on

// --- Sons : fréquence (Hz) et durée (ms) de chaque note ---

struct Note {
  uint16_t frequencyHz;
  uint16_t durationMs;
};

constexpr Note SOUND_START[] = {{523, 120}, {659, 120}, {784, 120}, {1047, 400}};
constexpr Note SOUND_HUNGRY[] = {{400, 150}, {350, 150}, {300, 300}};
constexpr Note SOUND_BORED[] = {{500, 120}, {650, 120}, {800, 200}};
constexpr Note SOUND_SUCCESS[] = {{600, 100}, {800, 100}, {1000, 200}};
constexpr Note SOUND_EVOLUTION[] = {{600, 120}, {750, 120}, {900, 120}, {1100, 150}, {1300, 300}};
constexpr Note SOUND_FAIL[] = {{500, 150}, {400, 150}, {300, 400}};

constexpr uint32_t NOTE_GAP_MS = 30;

// --- État du jeu ---

uint8_t previousStage = 0;

// --- Fonctions ---

// Une longueur en unités de 128 px sur cette dalle : v * width() / 128.
int16_t units(int16_t v128) {
  return (int32_t)v128 * screen.width() / 128;
}

// La taille d'un pixel de la disposition en 128 px : 1 sur 128 px, 2 sur 240 px.
int16_t pixelFactor() {
  const int16_t factor = (screen.width() + 64) / 128;
  return factor < 1 ? 1 : factor;
}

// Règle tous les boutons du D-PAD en entrées avec résistance de rappel.
void setupButtons() {
  for (const DpadButton& b : BUTTONS) {
    expander.setup(b.pin, MCP23009_DIR_INPUT, MCP23009_PULLUP);
  }
}

// Lit le D-PAD une fois : le bouton appuyé, rendu une fois relâché, ou
// Button::NONE quand aucun bouton n'est appuyé.
Button pollButton() {
  for (const DpadButton& b : BUTTONS) {
    if (expander.getLevel(b.pin) == MCP23009_LOGIC_LOW) {
      while (expander.getLevel(b.pin) == MCP23009_LOGIC_LOW) {
        delay(20);
      }
      return b.button;
    }
  }
  return Button::NONE;
}

// Dessine un sprite en pixel art centré sur l'écran, son centre à la ligne cy
// (en pixels). Chaque pixel du sprite est un carré de scale * pixelFactor() px.
void drawCharacter(int16_t cy, uint8_t scale, const char* const sprite[SPRITE_ROWS]) {
  const int16_t block = scale * pixelFactor();
  const int16_t columns = strlen(sprite[0]);
  const int16_t x0 = screen.width() / 2 - columns * block / 2;
  const int16_t y0 = cy - (int16_t)SPRITE_ROWS * block / 2;
  for (size_t y = 0; y < SPRITE_ROWS; y++) {
    for (int16_t x = 0; x < columns; x++) {
      if (sprite[y][x] == '#') {
        screen.rect(x0 + x * block, y0 + y * block, block, block, STEAMI_WHITE, true);
      }
    }
  }
}

// Écrit un texte centré horizontalement, son haut à la ligne y (unités de 128 px).
void textCentered(const char* text, int16_t y) {
  screen.text(text, screen.width() / 2 - screen.textWidth(text) / 2, units(y));
}

// Le stade de croissance de la créature pour une charge : 1, 2 ou 3. Le stade
// est aussi l'échelle du sprite : la créature grandit quand la batterie se vide.
uint8_t stageScale(uint8_t charge) {
  if (charge >= 70) {
    return 1;
  }
  if (charge >= 40) {
    return 2;
  }
  return 3;
}

// Dessine une image du jeu : sprite, besoin, charge et menu d'actions.
void createScreen(int selectedIndex, const char* need, const char* const sprite[SPRITE_ROWS],
                  uint8_t charge) {
  screen.clear();
  textCentered(need, NEED_Y);
  char chargeText[4];
  snprintf(chargeText, sizeof(chargeText), "%u", (unsigned)charge);
  textCentered(chargeText, CHARGE_Y);

  drawCharacter(units(SPRITE_Y), stageScale(charge), sprite);

  for (int index = 0; index < ACTION_COUNT; index++) {
    char item[8];
    snprintf(item, sizeof(item), "%c%s", index == selectedIndex ? '>' : ' ',
               ACTION_LABELS[index]);
    textCentered(item, ITEM_Y + index * ITEM_SPACING);
  }

  screen.show();
}

// Affiche l'écran de fin de partie.
void createGameOverScreen() {
  screen.clear();
  textCentered("Fin de partie", NEED_Y);
  drawCharacter(units(SPRITE_Y), 3, SPRITE_DEAD);
  screen.show();
}

// Vérifie que l'action choisie répond au besoin du moment.
bool actionCheck(int selectedIndex, Need need) {
  return (need == BORED && selectedIndex == PLAY) || (need == HUNGRY && selectedIndex == FOOD);
}

// Joue une courte mélodie, avec un court silence après chaque note.
template <size_t N>
void soundEffect(const Note (&melody)[N]) {
  for (const Note& note : melody) {
    tone(BUZZER_PIN, note.frequencyHz);
    delay(note.durationMs);
    noTone(BUZZER_PIN);
    delay(NOTE_GAP_MS);
  }
}

// --- Jeu ---

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {
    // Attendre jusqu'à 2 s que le port série USB soit prêt, pour ne pas perdre
    // le message ci-dessous.
  }
  screen.begin();

  if (!fuelGauge.begin()) {
    Serial.println("BQ27441 absent : vérifier le câblage.");
    screen.clear();
    screen.title("Tamagotchi");
    screen.text("Pas de jauge", SteamiAt::CENTER, STEAMI_RED);
    screen.show();
    while (true) {
      delay(1000);
    }
  }

  expander.begin();
  setupButtons();
  pinMode(BUZZER_PIN, OUTPUT);
  randomSeed(analogRead(0));

  Serial.println("Tamagotchi - UP/DOWN pour choisir, LEFT pour valider.");
  soundEffect(SOUND_START);
  previousStage = stageScale(fuelGauge.stateOfCharge());
}

// Une manche du jeu.
void loop() {
  int selectedIndex = 0;
  const uint8_t charge = fuelGauge.stateOfCharge();

  // Évolution : le stade de croissance a changé (il monte quand la batterie se
  // vide, il redescend si elle se charge)
  const uint8_t stage = stageScale(charge);
  if (stage != previousStage) {
    soundEffect(SOUND_EVOLUTION);
    previousStage = stage;
  }

  // Phase de repos
  createScreen(selectedIndex, " ", SPRITE_BASE, charge);
  delay(IDLE_DISPLAY_MS);

  // Phase du besoin
  const Need need = (Need)random(NEED_COUNT);
  const char* const* sprite;
  if (need == BORED) {
    sprite = SPRITE_SAD;
    soundEffect(SOUND_BORED);
  } else {
    sprite = SPRITE_HUNGRY;
    soundEffect(SOUND_HUNGRY);
  }

  createScreen(selectedIndex, NEED_TEXTS[need], sprite, charge);

  // Phase de réponse
  const uint32_t start = millis();
  bool win = false;

  while (millis() - start < RESPONSE_TIMEOUT_MS) {
    const Button button = pollButton();
    if (button == Button::UP) {
      selectedIndex = (selectedIndex + ACTION_COUNT - 1) % ACTION_COUNT;
      createScreen(selectedIndex, NEED_TEXTS[need], sprite, charge);
    } else if (button == Button::DOWN) {
      selectedIndex = (selectedIndex + 1) % ACTION_COUNT;
      createScreen(selectedIndex, NEED_TEXTS[need], sprite, charge);
    } else if (button == Button::LEFT) {
      win = actionCheck(selectedIndex, need);
      break;
    }
    delay(20);
  }

  // Phase du résultat
  if (win) {
    createScreen(selectedIndex, NEED_TEXTS[need], SPRITE_HAPPY, charge);
    soundEffect(SOUND_SUCCESS);
  } else {
    createScreen(selectedIndex, NEED_TEXTS[need], SPRITE_ANGRY, charge);
    soundEffect(SOUND_FAIL);
  }
  delay(RESULT_DISPLAY_MS);

  if (charge < GAME_OVER_PERCENT) {
    soundEffect(SOUND_EVOLUTION);
    createGameOverScreen();
    Serial.print("Fin de partie : la batterie est sous ");
    Serial.print(GAME_OVER_PERCENT);
    Serial.println(" %.");
    while (true) {
      delay(1000);
    }
  }
}
