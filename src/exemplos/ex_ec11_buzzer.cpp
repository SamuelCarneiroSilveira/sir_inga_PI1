// Exemplo: encoder rotativo EC11 (giro + botao) e buzzer ativo.
//   EC11: A = GPIO22, B = GPIO21 (pull-up 10k + 1k + 10..100 nF na placa), botao = GPIO36 (BAIXO = apertado)
//   4 transicoes de quadratura por clique (detente). Medido: 0 erros.
//   Buzzer ativo (~2,4 kHz) no GPIO32: ALTO = toca, sem PWM.
//   GPIO36 pode dar pulso falso quando o ADC/Wi-Fi liga (errata ESP32): use leitura periodica.
#include <Arduino.h>
#include "pinos.h"

void bip(int ms) { digitalWrite(PINO_BUZZER, HIGH); delay(ms); digitalWrite(PINO_BUZZER, LOW); }

// indice = (estado_anterior << 2) | estado_atual ; estado = (A << 1) | B
const int8_t TAB[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
uint8_t estAB = 0;
long bruto = 0, mostrado = 0;
int erros = 0;

bool btnEstado = false, btnBruto = false;
unsigned long btnT = 0, btnApertouEm = 0;

void setup() {
  pinMode(PINO_NENBL, OUTPUT); digitalWrite(PINO_NENBL, HIGH);
  pinMode(PINO_BUZZER, OUTPUT); digitalWrite(PINO_BUZZER, LOW);
  pinMode(PINO_EC11_A, INPUT); pinMode(PINO_EC11_B, INPUT); pinMode(PINO_EC11_BOTAO, INPUT);
  pinMode(PINO_LED1, OUTPUT); pinMode(PINO_LED2, OUTPUT);
  Serial.begin(115200); delay(300);
  Serial.println("\nex_ec11_buzzer: 2 bips curtos e 1 longo");
  bip(100); delay(150); bip(100); delay(150); bip(500);
  estAB = (digitalRead(PINO_EC11_A) << 1) | digitalRead(PINO_EC11_B);
}

void loop() {
  const uint8_t novo = (digitalRead(PINO_EC11_A) << 1) | digitalRead(PINO_EC11_B);
  if (novo != estAB) {
    const int8_t d = TAB[(estAB << 2) | novo];
    if (d == 0) erros++;
    bruto += d;
    estAB = novo;
    digitalWrite(PINO_LED2, d > 0); digitalWrite(PINO_LED1, d < 0);
  }
  if (bruto != mostrado && novo == 0b11) {   // repouso do EC11: A e B altos
    Serial.printf("EC11: cliques=%ld (%s) erros=%d\n", bruto / 4, bruto > mostrado ? "+" : "-", erros);
    mostrado = bruto;
  }

  const unsigned long agora = millis();
  const bool b = digitalRead(PINO_EC11_BOTAO) == LOW;
  if (b != btnBruto) { btnBruto = b; btnT = agora; }
  if (b != btnEstado && agora - btnT >= 30) {
    btnEstado = b;
    if (b) btnApertouEm = agora;
    else {
      const unsigned long dur = agora - btnApertouEm;
      Serial.printf("Botao: %lu ms -> clique %s\n", dur, dur > 1000 ? "LONGO" : "curto");
      bip(dur > 1000 ? 400 : 60);
    }
  }
  delayMicroseconds(200);
}
