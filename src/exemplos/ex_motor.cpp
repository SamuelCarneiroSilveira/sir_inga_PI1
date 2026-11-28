// Exemplo: motor de passo pelo DRV8825, sem biblioteca (STEP/DIR "na mao").
// Da 1 volta subindo e 1 volta descendo, desabilita 2 s e repete. Le o nFAULT o tempo todo.
//
// Hardware validado (27/11/2026):
//   - fonte de 12 V obrigatoria (o DRV8825 precisa de VM >= 8,2 V; com 5 V o nFAULT fica baixo)
//   - microstep pelos jumpers do H2 (o firmware nao le): MICROSTEP em config_mecanica.h
//   - nENBL BAIXO = habilitado (pull-up R64 deixa desabilitado no boot)
//   - DIR: ver DIR_INVERTIDO em config_mecanica.h (com true, DIR alto = desce)
//   - VREF 0,37 V (~0,74 A/fase): com mais corrente o driver aquece e dispara nFAULT (TSD)
//   - fuso de 1 mm/volta -> 200*16 = 3200 micropassos por mm
// O firmware completo usa a FastAccelStepper (rampa por hardware); aqui e o minimo para testar.
#include <Arduino.h>
#include "config_mecanica.h"
#include "pinos.h"

const long PASSOS_VOLTA = (long)PASSOS_POR_VOLTA * MICROSTEP;
const float VOLTAS_POR_S = 0.5f;
const bool NIVEL_DIR_SOBE = DIR_INVERTIDO ? LOW : HIGH;

bool falha() { return digitalRead(PINO_NFAULT) == LOW; }

void habilitar(bool on) {
  digitalWrite(PINO_NENBL, on ? LOW : HIGH);
  if (on) delay(2);  // tempo para o driver estabilizar
}

// Retorna false se o nFAULT acionar.
bool girar(long passos, bool sobe) {
  digitalWrite(PINO_DIR, sobe ? NIVEL_DIR_SOBE : !NIVEL_DIR_SOBE);
  delayMicroseconds(5);  // DRV8825 pede >= 650 ns entre DIR e STEP
  const unsigned periodo = (unsigned)(1e6f / (VOLTAS_POR_S * PASSOS_VOLTA));
  for (long i = 0; i < passos; i++) {
    digitalWrite(PINO_STEP, HIGH); delayMicroseconds(3);   // pulso >= 1,9 us
    digitalWrite(PINO_STEP, LOW);  delayMicroseconds(periodo - 3);
    if (falha()) { Serial.printf("  nFAULT baixo no passo %ld!\n", i); return false; }
  }
  return true;
}

void setup() {
  pinMode(PINO_NENBL, OUTPUT); digitalWrite(PINO_NENBL, HIGH);
  pinMode(PINO_STEP, OUTPUT);  digitalWrite(PINO_STEP, LOW);
  pinMode(PINO_DIR, OUTPUT);
  pinMode(PINO_NFAULT, INPUT);   // dreno aberto com pull-up R65
  pinMode(PINO_LED1, OUTPUT); pinMode(PINO_LED2, OUTPUT);
  Serial.begin(115200); delay(300);
  Serial.printf("\nex_motor: %ld micropassos/volta, %.1f volta/s\n", PASSOS_VOLTA, VOLTAS_POR_S);
  Serial.printf("nFAULT no inicio: %s\n", falha() ? "FALHA (fonte de 12 V ligada?)" : "ok");
}

void loop() {
  habilitar(true);
  digitalWrite(PINO_LED2, HIGH);
  Serial.println("Subindo 1 volta");
  bool ok = girar(PASSOS_VOLTA, true);
  digitalWrite(PINO_LED2, LOW);
  delay(500);
  if (ok) {
    digitalWrite(PINO_LED1, HIGH);
    Serial.println("Descendo 1 volta");
    girar(PASSOS_VOLTA, false);
    digitalWrite(PINO_LED1, LOW);
  }
  habilitar(false);
  Serial.printf("Desabilitado. nFAULT: %s\n\n", falha() ? "FALHA" : "ok");
  delay(2000);
}
