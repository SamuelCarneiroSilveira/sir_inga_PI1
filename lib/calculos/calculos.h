// Funcoes puras (sem hardware), testadas no env:native.
#pragma once
#include <stdint.h>

namespace calc {

constexpr float PI_F = 3.14159265358979f;
constexpr float DOIS_PI_F = 2.0f * PI_F;

// Resto sempre em [0, m), mesmo para a negativo.
int32_t modPositivo(int32_t a, int32_t m);

// Diferenca entre duas leituras de um contador que da a volta em `modulo`
// (PCNT com limite em +-modulo). Vale enquanto |diferenca real| < modulo/2.
int32_t deltaModular(int32_t novo, int32_t antigo, int32_t modulo);

// Angulo em radianos [0, 2pi) a partir das contagens do encoder.
// `referencia` e a contagem no pulso de Index (zero mecanico).
float contagensParaRad(int64_t contagens, int64_t referencia, int32_t contagensPorVolta);

// Posicao em % entre o fim de curso inferior (0 %) e o superior (100 %),
// limitada a [0, 100]. Funciona com qualquer sinal de contagem de passos.
// Retorna -1 se os dois fins de curso estao na mesma posicao (curso desconhecido).
float posicaoParaPct(int32_t pos, int32_t posInferior, int32_t posSuperior);

// Micropassos por segundo para uma velocidade em rpm.
uint32_t rpmParaPassosPorSegundo(float rpm, int passosPorVolta, int microstep);

// Voltas do motor convertidas em micropassos.
int32_t voltasParaPassos(float voltas, int passosPorVolta, int microstep);

// Acumula contagens do EC11 e devolve quantos "cliques" inteiros completaram.
// O resto fica guardado em *resto (vale para os dois sentidos).
int32_t contagensParaDetentes(int32_t* resto, int32_t novasContagens, int32_t contagensPorDetente);

// Proxima tela, girando em ciclo [0, total).
int proximaTela(int atual, int32_t passos, int total);

}  // namespace calc
