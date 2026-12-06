// Activité « Allumer les LED une fois », portée du programme MicroPython activites/led-basic-toggle :
// https://github.com/steamicc/micropython-steami-sample/blob/v1.0.0/examples/activites/led-basic-toggle/main.py
//
// Allume les trois LED de la carte l'une après l'autre, une seule fois :
// bleue, rouge puis verte, une demi-seconde chacune. Tout se passe dans
// setup() ; loop() ne fait rien. RESET relance la séquence.
//
// Le croquis premiers-programmes/clignoter-led fait la même chose en boucle.
//
// Toujours écrire LED_RED, LED_GREEN et LED_BLUE : en MicroPython pyb.LED(1)
// est la rouge, alors qu'en Arduino LED1 est la bleue.

const unsigned long DUREE_MS = 500;  // temps d'allumage de chaque LED

void allumer(uint32_t led) {
  digitalWrite(led, HIGH);
  delay(DUREE_MS);
  digitalWrite(led, LOW);
}

void setup() {
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);

  allumer(LED_BLUE);
  allumer(LED_RED);
  allumer(LED_GREEN);
}

void loop() {
}
