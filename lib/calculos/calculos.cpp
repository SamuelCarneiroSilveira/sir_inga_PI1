#include "calculos.h"

namespace calc {

int32_t modPositivo(int32_t a, int32_t m) {
  int32_t r = a % m;
  return (r < 0) ? r + m : r;
}

int32_t deltaModular(int32_t novo, int32_t antigo, int32_t modulo) {
  int32_t d = novo - antigo;
  const int32_t meio = modulo / 2;
  if (d > meio) d -= modulo;
  if (d < -meio) d += modulo;
  return d;
}

float contagensParaRad(int64_t contagens, int64_t referencia, int32_t contagensPorVolta) {
  int64_t rel = (contagens - referencia) % contagensPorVolta;
  if (rel < 0) rel += contagensPorVolta;
  return (float)rel * DOIS_PI_F / (float)contagensPorVolta;
}

float posicaoParaPct(int32_t pos, int32_t posInferior, int32_t posSuperior) {
  const int32_t curso = posSuperior - posInferior;
  if (curso == 0) return -1.0f;
  float pct = 100.0f * (float)(pos - posInferior) / (float)curso;
  if (pct < 0.0f) pct = 0.0f;
  if (pct > 100.0f) pct = 100.0f;
  return pct;
}

uint32_t rpmParaPassosPorSegundo(float rpm, int passosPorVolta, int microstep) {
  if (rpm <= 0.0f) return 0;
  return (uint32_t)(rpm / 60.0f * (float)passosPorVolta * (float)microstep + 0.5f);
}

int32_t voltasParaPassos(float voltas, int passosPorVolta, int microstep) {
  return (int32_t)(voltas * (float)passosPorVolta * (float)microstep + 0.5f);
}

int32_t contagensParaDetentes(int32_t* resto, int32_t novasContagens, int32_t contagensPorDetente) {
  *resto += novasContagens;
  const int32_t detentes = *resto / contagensPorDetente;  // trunca em direcao ao zero
  *resto -= detentes * contagensPorDetente;
  return detentes;
}

int proximaTela(int atual, int32_t passos, int total) {
  return (int)modPositivo(atual + passos, total);
}

}  // namespace calc
