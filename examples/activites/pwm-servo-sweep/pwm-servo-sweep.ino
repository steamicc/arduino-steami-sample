// Activité « Test de servo moteur : balayage », portée du programme MicroPython activites/pwm-servo-sweep :
// https://github.com/steamicc/micropython-steami-sample/blob/v1.0.0/examples/activites/pwm-servo-sweep/main.py
//
// Balaie un servomoteur de -90° à +90° par pas de 10°, revient à -90°, puis
// le ramène au centre (0°). Chaque angle et son rapport cyclique partent sur
// le port série (115200 bauds).
//
// Câblage du servo : signal sur P0, alimentation sur le +5V, masse sur GND.
//
// Un servo standard attend une impulsion toutes les 20 ms (50 Hz) : 1 ms pour
// -90°, 1,5 ms pour 0° et 2 ms pour +90°, soit un rapport cyclique de 5 % à
// 10 %. La bibliothèque Servo, livrée avec le cœur STM32duino, produit ces
// impulsions sur n'importe quelle broche numérique.
//
// Écarts avec le programme MicroPython :
// - pas de recherche du Timer et du canal PWM de la broche : en MicroPython,
//   pyb.Timer ne marche que sur une broche reliée à un timer, alors que Servo
//   n'en a pas besoin ;
// - le signal sort sur P0 et non sur P11 : P11 est aussi la broche du bouton
//   B, qu'un appui mettrait à la masse pendant le test ;
// - l'impulsion est réglée à la microseconde près : le programme MicroPython
//   arrondit le rapport cyclique à un pourcentage entier (5 à 10 %), ce qui ne
//   laisse au servo que 6 positions et met le « centre » à 1,4 ms.
//
// Le test tourne une fois ; RESET le relance.

#include <Servo.h>

const uint8_t SERVO_PIN = P0;    // broche du signal du servo, à changer selon le câblage
const char* const SERVO_PIN_NAME = "P0";
const int PERIODE_US = 20000;    // 50 Hz, la fréquence standard d'un servo
const int PAS_DEGRES = 10;
const int PAUSE_MS = 300;        // entre deux angles

Servo servo;

// Largeur de l'impulsion pour un angle de -90 à +90 degrés :
// 1000 µs à -90°, 1500 µs à 0°, 2000 µs à +90°.
int angleVersImpulsion(int angle) {
  return 1500 + angle * 500 / 90;
}

// Règle le servo sur un angle et l'écrit sur le port série, avec le rapport
// cyclique en pourcentage et une décimale, comme le programme MicroPython.
void allerA(int angle) {
  const int impulsion = angleVersImpulsion(angle);
  servo.writeMicroseconds(impulsion);
  const int dixiemes = (impulsion * 1000 + PERIODE_US / 2) / PERIODE_US;  // en 0,1 %
  char s[48];
  snprintf(s, sizeof s, "  Angle : %4d° (rapport cyclique : %d.%d %%)", angle, dixiemes / 10, dixiemes % 10);
  Serial.println(s);
}

void ligneEgal(int n) {
  for (int i = 0; i < n; i++) {
    Serial.print('=');
  }
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  delay(1000);  // le temps d'ouvrir le moniteur série

  ligneEgal(60);
  Serial.println("Test de Servo Moteur - Balayage (Sweep)");
  ligneEgal(60);
  Serial.println();
  Serial.println("Configuration:");
  Serial.print("  Broche : ");
  Serial.println(SERVO_PIN_NAME);

  // Les écritures sont limitées à 1000-2000 µs : le servo ne force jamais en
  // butée. La première impulsion est celle de -90°, le départ du balayage.
  if (servo.attach(SERVO_PIN, 1000, 2000, angleVersImpulsion(-90)) == INVALID_SERVO) {
    Serial.println();
    Serial.println("✗ Erreur: aucun canal Servo disponible");
    return;
  }
  Serial.print("✓ Servo sur ");
  Serial.print(SERVO_PIN_NAME);
  Serial.println(" à 50Hz");

  Serial.println();
  Serial.println("Test de balayage du servo:");
  Serial.println("Le servo va bouger de -90° à +90° puis retour");
  Serial.println("Observez le mouvement du servo");
  Serial.println();

  Serial.println("Balayage vers la droite (-90° -> +90°)...");
  for (int angle = -90; angle <= 90; angle += PAS_DEGRES) {
    allerA(angle);
    delay(PAUSE_MS);
  }

  delay(500);

  Serial.println();
  Serial.println("Balayage vers la gauche (+90° -> -90°)...");
  for (int angle = 90; angle >= -90; angle -= PAS_DEGRES) {
    allerA(angle);
    delay(PAUSE_MS);
  }

  Serial.println();
  Serial.println("Retour au centre (0°)...");
  servo.writeMicroseconds(angleVersImpulsion(0));
  delay(500);

  Serial.println();
  Serial.println("✓ Test réussi!");
  Serial.print("  La pin ");
  Serial.print(SERVO_PIN_NAME);
  Serial.println(" fonctionne avec la bibliothèque Servo");

  servo.detach();  // plus d'impulsions : le servo se relâche

  Serial.println();
  ligneEgal(60);
  Serial.println("Test terminé");
  ligneEgal(60);
}

void loop() {
}
