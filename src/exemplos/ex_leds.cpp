// Exemplo: LEDs da placa (LED1 = GPIO4, LED2 = GPIO2, alto = aceso), piscando alternados.
// GPIO2 e pino de boot: tem que estar BAIXO na gravacao. O LED com resistor ao GND garante isso;
// so configure como saida depois do boot (no setup).
#include <Arduino.h>
#include "pinos.h"

const unsigned long INTERVALO_MS = 250;

void setup() {
  Serial.begin(115200);
  pinMode(PINO_NENBL, OUTPUT); digitalWrite(PINO_NENBL, HIGH);   // motor desabilitado
  pinMode(PINO_LED1, OUTPUT);
  pinMode(PINO_LED2, OUTPUT);
  digitalWrite(PINO_LED1, HIGH);
  digitalWrite(PINO_LED2, LOW);
  Serial.println("\nex_leds: LED1 (GPIO4) e LED2 (GPIO2) alternando");
}

void loop() {
  delay(INTERVALO_MS);
  const bool a = digitalRead(PINO_LED1);
  digitalWrite(PINO_LED1, !a);
  digitalWrite(PINO_LED2, a);
}
