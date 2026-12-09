// Activité « Interrupteur à claquement », portée du programme MicroPython activites/clap-led :
// https://github.com/steamicc/micropython-steami-sample/blob/v1.0.0/examples/activites/clap-led/main.py
//
// Chaque claquement de mains allume ou éteint la LED bleue. Le microphone
// mesure le son sur des fenêtres courtes de 10 ms : un claquement (un son
// fort de quelques millisecondes) ressort du bruit de fond. Une fenêtre plus
// forte que CLAP_DB compte comme un claquement. Après un claquement, le
// croquis ignore le son pendant HOLD_OFF_MS, pour que l'écho du même
// claquement ne compte pas deux fois.
//
// L'écran n'est redessiné qu'après un claquement, pendant cette pause :
// dessiner une image prend plus longtemps qu'une fenêtre, et un claquement
// fait pendant le dessin serait manqué. Moniteur série à 115200 bauds.

#include <SteamiScreen.h>
#include <SteamiMicrophone.h>

const uint16_t WINDOW_MS = 10;     // fenêtres courtes : un claquement en remplit une bonne part
const float CLAP_DB = 80;          // dB SPL : le monter dans une pièce bruyante, le baisser pour un claquement lointain
const uint32_t HOLD_OFF_MS = 300;  // ignore l'écho d'un claquement

SteamiScreen ecran;
SteamiMicrophone micro;
bool on = false;
int claps = 0;

void draw() {
  ecran.clear();
  ecran.title("CLAQUEMENTS");
  if (on) {
    ecran.value("ON", nullptr, STEAMI_BLUE);
  } else {
    ecran.value("OFF", nullptr, STEAMI_GRAY);
  }
  char ligne[16];
  snprintf(ligne, sizeof(ligne), "Nombre : %d", claps);
  ecran.subtitle(ligne, "Taper des mains");
  ecran.show();
}

void setup() {
  Serial.begin(115200);
  // L'écran d'abord : son image demande un grand bloc de mémoire.
  ecran.begin();

  pinMode(LED_BLUE, OUTPUT);         // les LED de la carte sont allumées ou éteintes (pas de variation)
  digitalWrite(LED_BLUE, LOW);

  if (!micro.begin()) {
    Serial.print("Pas de microphone : ");
    Serial.println(micro.error());
    ecran.clear();
    ecran.title("CLAQUEMENTS");
    ecran.subtitle("Pas de micro", micro.error());
    ecran.show();
    while (true) {
      delay(1000);
    }
  }

  micro.setWindow(WINDOW_MS);
  draw();
  Serial.println("Taper des mains près de la carte.");
}

void loop() {
  if (micro.levelReady() && micro.isLoud(CLAP_DB)) {
    uint32_t clapMs = millis();
    claps++;
    on = !on;
    digitalWrite(LED_BLUE, on ? HIGH : LOW);
    Serial.print("Claquement ");
    Serial.print(claps);
    Serial.println(on ? " : LED allumée" : " : LED éteinte");
    draw();
    // Attend la fin de la pause, puis oublie les fenêtres de l'écho.
    while (millis() - clapMs < HOLD_OFF_MS) {
      delay(10);
    }
    micro.read();
  }
  delay(1);
}
