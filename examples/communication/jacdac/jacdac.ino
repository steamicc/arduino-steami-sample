// Croquis de la page du wiki « Liaisons série (UART) (docs/software/arduino/explorer/broches/uart.md) ».

// Envoie un texte sur la ligne du connecteur Jacdac (USART1) et le relit, sans
// rien brancher : TX et RX partagent la ligne. Recommence toutes les 2 secondes.

Uart jacdac(JACDAC_DATA_RX, JACDAC_DATA_TX);  // USART1, connecteur Jacdac

void setup() {
  Serial.begin(115200);
  jacdac.begin(9600);
}

void loop() {
  while (jacdac.available()) {  // vide ce qui a été reçu avant
    jacdac.read();
  }
  jacdac.print("STeaMi");
  jacdac.flush();  // attend la fin de l'envoi
  delay(20);

  Serial.print("Relu : ");
  while (jacdac.available()) {
    Serial.write(jacdac.read());
  }
  Serial.println();  // STeaMi : TX et RX partagent la ligne
  delay(2000);
}
