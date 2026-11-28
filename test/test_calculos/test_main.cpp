// Testes das funcoes puras: pio test -e native
#include <unity.h>

#include "calculos.h"

using namespace calc;

void setUp() {}
void tearDown() {}

static void test_mod_positivo() {
  TEST_ASSERT_EQUAL_INT32(3, modPositivo(3, 10));
  TEST_ASSERT_EQUAL_INT32(7, modPositivo(-3, 10));
  TEST_ASSERT_EQUAL_INT32(0, modPositivo(-10, 10));
}

static void test_delta_modular_sem_volta() {
  TEST_ASSERT_EQUAL_INT32(5, deltaModular(105, 100, 30720));
  TEST_ASSERT_EQUAL_INT32(-5, deltaModular(95, 100, 30720));
}

static void test_delta_modular_na_volta() {
  // PCNT subindo: 30719 -> 0 -> 3 (zera ao chegar no limite)
  TEST_ASSERT_EQUAL_INT32(4, deltaModular(3, 30719, 30720));
  // PCNT descendo: -30719 -> 0 -> -2
  TEST_ASSERT_EQUAL_INT32(-3, deltaModular(-2, -30719, 30720));
}

static void test_angulo_zero_e_meia_volta() {
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.0f, contagensParaRad(0, 0, 1024));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, PI_F, contagensParaRad(512, 0, 1024));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, PI_F / 2.0f, contagensParaRad(256, 0, 1024));
}

static void test_angulo_varias_voltas_e_negativo() {
  // 3 voltas + 1/4 continua sendo pi/2
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, PI_F / 2.0f, contagensParaRad(3 * 1024 + 256, 0, 1024));
  // -1/4 de volta = 3/4 de volta = 3pi/2
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.5f * PI_F, contagensParaRad(-256, 0, 1024));
  // Sempre em [0, 2pi)
  const float r = contagensParaRad(1023, 0, 1024);
  TEST_ASSERT_TRUE(r >= 0.0f && r < DOIS_PI_F);
}

static void test_angulo_com_referencia_do_index() {
  // Index visto na contagem 1000: a contagem 1000 vira o zero
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.0f, contagensParaRad(1000, 1000, 1024));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, PI_F, contagensParaRad(1000 + 512, 1000, 1024));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, PI_F, contagensParaRad(1000 - 512, 1000, 1024));
}

static void test_pct_normal() {
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 0.0f, posicaoParaPct(0, 0, 10000));
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 50.0f, posicaoParaPct(5000, 0, 10000));
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 100.0f, posicaoParaPct(10000, 0, 10000));
}

static void test_pct_sentido_invertido() {
  // Se os passos para cima forem negativos, a conta continua certa
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 25.0f, posicaoParaPct(-2500, 0, -10000));
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 0.0f, posicaoParaPct(0, 0, -10000));
}

static void test_pct_limitado() {
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 0.0f, posicaoParaPct(-50, 0, 10000));
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 100.0f, posicaoParaPct(10200, 0, 10000));
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, -1.0f, posicaoParaPct(10, 500, 500));  // curso desconhecido
}

static void test_rpm_para_passos() {
  TEST_ASSERT_EQUAL_UINT32(3200, rpmParaPassosPorSegundo(60.0f, 200, 16));
  TEST_ASSERT_EQUAL_UINT32(400, rpmParaPassosPorSegundo(120.0f, 200, 1));
  TEST_ASSERT_EQUAL_UINT32(0, rpmParaPassosPorSegundo(-5.0f, 200, 16));
}

static void test_voltas_para_passos() {
  TEST_ASSERT_EQUAL_INT32(3200, voltasParaPassos(1.0f, 200, 16));
  TEST_ASSERT_EQUAL_INT32(800, voltasParaPassos(0.25f, 200, 16));
  TEST_ASSERT_EQUAL_INT32(192000, voltasParaPassos(60.0f, 200, 16));
}

static void test_detentes_ec11() {
  int32_t resto = 0;
  TEST_ASSERT_EQUAL_INT32(0, contagensParaDetentes(&resto, 3, 4));
  TEST_ASSERT_EQUAL_INT32(1, contagensParaDetentes(&resto, 1, 4));
  TEST_ASSERT_EQUAL_INT32(0, resto);
  TEST_ASSERT_EQUAL_INT32(2, contagensParaDetentes(&resto, 9, 4));
  TEST_ASSERT_EQUAL_INT32(1, resto);
  // Voltando: o resto positivo e descontado antes
  TEST_ASSERT_EQUAL_INT32(-1, contagensParaDetentes(&resto, -5, 4));
  TEST_ASSERT_EQUAL_INT32(0, resto);
  TEST_ASSERT_EQUAL_INT32(0, contagensParaDetentes(&resto, -3, 4));
  TEST_ASSERT_EQUAL_INT32(-1, contagensParaDetentes(&resto, -1, 4));
}

static void test_proxima_tela_em_ciclo() {
  TEST_ASSERT_EQUAL_INT(1, proximaTela(0, 1, 3));
  TEST_ASSERT_EQUAL_INT(0, proximaTela(2, 1, 3));
  TEST_ASSERT_EQUAL_INT(2, proximaTela(0, -1, 3));
  TEST_ASSERT_EQUAL_INT(1, proximaTela(0, 4, 3));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_mod_positivo);
  RUN_TEST(test_delta_modular_sem_volta);
  RUN_TEST(test_delta_modular_na_volta);
  RUN_TEST(test_angulo_zero_e_meia_volta);
  RUN_TEST(test_angulo_varias_voltas_e_negativo);
  RUN_TEST(test_angulo_com_referencia_do_index);
  RUN_TEST(test_pct_normal);
  RUN_TEST(test_pct_sentido_invertido);
  RUN_TEST(test_pct_limitado);
  RUN_TEST(test_rpm_para_passos);
  RUN_TEST(test_voltas_para_passos);
  RUN_TEST(test_detentes_ec11);
  RUN_TEST(test_proxima_tela_em_ciclo);
  return UNITY_END();
}
