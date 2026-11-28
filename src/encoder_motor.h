// Encoder magnetico AS5040 no eixo do motor (quadratura A/B + Index).
#pragma once
#include <stdint.h>

struct LeituraEncoder {
  int64_t contagens;    // total acumulado desde o boot (x4)
  float rad;            // angulo em [0, 2pi). Zero no pulso de Index, se ja apareceu
  bool indexVisto;      // ja passou pelo Index (o angulo e absoluto)
  uint32_t indexes;     // quantos pulsos de Index desde o boot
};

void encoder_motor_iniciar();
// Le o PCNT e trata o Index. Chamar a cada poucos ms (feito pela task de movimento).
void encoder_motor_atualizar();
// Copia segura para qualquer task.
LeituraEncoder encoder_motor_ler();
