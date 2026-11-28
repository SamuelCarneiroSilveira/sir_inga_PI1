#include "encoder_motor.h"

#include <Arduino.h>

#include "calculos.h"
#include "config_mecanica.h"
#include "pinos.h"
#include "quadratura.h"

static Quadratura s_quad;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static LeituraEncoder s_leitura = {};
static int64_t s_referencia = 0;  // contagem no ultimo Index

static volatile bool s_indexPendente = false;
static volatile int16_t s_indexBruto = 0;
static volatile uint32_t s_indexes = 0;

// Index: guarda o valor do contador no exato momento do pulso.
static void IRAM_ATTR isrIndex() {
  s_indexBruto = s_quad.lerBruto();
  s_indexPendente = true;
  s_indexes = s_indexes + 1;
}

void encoder_motor_iniciar() {
  // Filtro de 1,25 us: bem abaixo do intervalo entre bordas na velocidade maxima.
  s_quad.iniciar(PCNT_UNIT_6, PINO_AS5040_A, PINO_AS5040_B, 100, AS5040_INVERTIDO);
  pinMode(PINO_AS5040_INDEX, INPUT);  // divisor 4,7k/10k na placa
  attachInterrupt(digitalPinToInterrupt(PINO_AS5040_INDEX), isrIndex, RISING);
}

void encoder_motor_atualizar() {
  const int64_t total = s_quad.atualizar();
  bool indexVisto = s_leitura.indexVisto;
  if (s_indexPendente) {
    s_indexPendente = false;
    s_referencia = s_quad.brutoParaTotal(s_indexBruto);
    indexVisto = true;
  }
  const float rad = calc::contagensParaRad(total, s_referencia, AS5040_CONTAGENS_POR_VOLTA);

  portENTER_CRITICAL(&s_mux);
  s_leitura.contagens = total;
  s_leitura.rad = rad;
  s_leitura.indexVisto = indexVisto;
  s_leitura.indexes = s_indexes;
  portEXIT_CRITICAL(&s_mux);
}

LeituraEncoder encoder_motor_ler() {
  portENTER_CRITICAL(&s_mux);
  const LeituraEncoder copia = s_leitura;
  portEXIT_CRITICAL(&s_mux);
  return copia;
}
