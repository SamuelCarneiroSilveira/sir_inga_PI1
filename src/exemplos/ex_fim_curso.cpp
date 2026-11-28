// Exemplo: fins de curso com debounce. Motor desabilitado.
//   J_END1 -> GPIO39, J_END2 -> GPIO34 (so entrada, sem pull interno).
//   Na placa: pull-up 4,7k + 1k serie + 100 nF. BAIXO = acionado.
//   Na montagem: J_END1 = embaixo, J_END2 = em cima (FIM_INFERIOR_CONECTOR em config_mecanica.h).
//   Chave: ligar COMUM + NA. No microswitch usado: terminal de baixo = C, meio = NA, cima = NF.
//   GPIO39 (e 36) pode dar pulso falso quando o ADC/Wi-Fi liga (errata ESP32 3.11): use leitura
//   periodica com debounce, nao interrupcao por borda sozinha.
#include <Arduino.h>
#include "config_mecanica.h"
#include "pinos.h"

const unsigned DEBOUNCE_MS = 50;

struct Chave {
  int pino, led; const char* nome;
  bool estado, bruto; unsigned long t; int contagem;
};

Chave ch[2] = {
  {PINO_FIM_J_END1, PINO_LED2, FIM_INFERIOR_CONECTOR == 1 ? "J_END1 (embaixo)" : "J_END1 (em cima)", false, false, 0, 0},
  {PINO_FIM_J_END2, PINO_LED1, FIM_INFERIOR_CONECTOR == 1 ? "J_END2 (em cima)" : "J_END2 (embaixo)", false, false, 0, 0},
};

void setup() {
  pinMode(PINO_NENBL, OUTPUT); digitalWrite(PINO_NENBL, HIGH);
  Serial.begin(115200); delay(300);
  Serial.println("\nex_fim_curso");
  for (auto& c : ch) {
    pinMode(c.pino, INPUT);
    pinMode(c.led, OUTPUT);
    c.estado = c.bruto = digitalRead(c.pino) == LOW;
    digitalWrite(c.led, c.estado);
    Serial.printf("%s: %s\n", c.nome, c.estado ? "ACIONADO" : "livre");
  }
}

void loop() {
  const unsigned long agora = millis();
  for (auto& c : ch) {
    const bool b = digitalRead(c.pino) == LOW;
    if (b != c.bruto) { c.bruto = b; c.t = agora; }
    if (b != c.estado && agora - c.t >= DEBOUNCE_MS) {
      c.estado = b;
      if (b) c.contagem++;
      digitalWrite(c.led, b);
      Serial.printf("%s: %s (acionamentos: %d)\n", c.nome, b ? "ACIONADO" : "livre", c.contagem);
    }
  }
  delay(2);
}
