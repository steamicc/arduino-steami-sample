// Croquis de la page du wiki « Timers et interruptions (docs/software/arduino/explorer/avance/timers.md) ».

// TIM2 : tone() utilise TIM17 et Servo TIM16 ; TIM2 ne sert par ailleurs
// qu'au PWM de P1, P3 et P8, que ce croquis n'utilise pas.
HardwareTimer timer;

volatile uint32_t appels = 0;  // volatile : modifiées dans l'interruption,
volatile bool tic = false;     // lues dans loop()
unsigned long debut;
bool fini = false;

// Le callback s'exécute dans l'interruption : il ne fait que lever un drapeau.
void auTic() {
  appels++;
  tic = true;
}

void setup() {
  Serial.begin(115200);
  timer.setup(TIM2);
  timer.setOverflow(4, HERTZ_FORMAT);  // 4 fois par seconde : toutes les 250 ms
  timer.attachInterrupt(auTic);
  debut = millis();
  timer.resume();
}

void loop() {
  if (fini) {
    return;
  }
  if (tic) {
    tic = false;
    Serial.print("Tic à ");
    Serial.print(millis() - debut);
    Serial.println(" ms");
  }
  if (millis() - debut >= 3000) {
    timer.pause();  // arrête le timer : plus d'appels
    fini = true;
    Serial.print("Appels du callback : ");
    Serial.println(appels);
  }
}
