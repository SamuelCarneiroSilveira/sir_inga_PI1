#include "quadratura.h"

#include <driver/gpio.h>
#include <soc/pcnt_struct.h>

#include "calculos.h"

bool Quadratura::iniciar(pcnt_unit_t unidade, int pinoA, int pinoB, uint16_t filtroCiclosApb,
                         bool invertido) {
  unidade_ = unidade;
  sinal_ = invertido ? -1 : 1;

  // Decodificacao x4 (mesma do exemplo de encoder rotativo do ESP-IDF).
  pcnt_config_t cfg = {};
  cfg.pulse_gpio_num = pinoA;
  cfg.ctrl_gpio_num = pinoB;
  cfg.channel = PCNT_CHANNEL_0;
  cfg.unit = unidade;
  cfg.pos_mode = PCNT_COUNT_DEC;
  cfg.neg_mode = PCNT_COUNT_INC;
  cfg.lctrl_mode = PCNT_MODE_REVERSE;
  cfg.hctrl_mode = PCNT_MODE_KEEP;
  cfg.counter_h_lim = MODULO;
  cfg.counter_l_lim = -MODULO;
  if (pcnt_unit_config(&cfg) != ESP_OK) return false;

  cfg.pulse_gpio_num = pinoB;
  cfg.ctrl_gpio_num = pinoA;
  cfg.channel = PCNT_CHANNEL_1;
  cfg.pos_mode = PCNT_COUNT_INC;
  cfg.neg_mode = PCNT_COUNT_DEC;
  if (pcnt_unit_config(&cfg) != ESP_OK) return false;

  // O driver liga o pull-up interno; a placa ja tem os pulls externos.
  // No AS5040 o pull-up interno atrapalharia o divisor (que deixa 0 V com o encoder ausente).
  gpio_set_pull_mode((gpio_num_t)pinoA, GPIO_FLOATING);
  gpio_set_pull_mode((gpio_num_t)pinoB, GPIO_FLOATING);

  if (filtroCiclosApb > 1023) filtroCiclosApb = 1023;
  pcnt_set_filter_value(unidade, filtroCiclosApb);
  pcnt_filter_enable(unidade);

  pcnt_counter_pause(unidade);
  pcnt_counter_clear(unidade);
  pcnt_counter_resume(unidade);

  ultimoBruto_ = 0;
  total_ = 0;
  return true;
}

int16_t IRAM_ATTR Quadratura::lerBruto() const {
  return (int16_t)PCNT.cnt_unit[unidade_].cnt_val;
}

int64_t Quadratura::atualizar() {
  const int16_t bruto = lerBruto();
  total_ += sinal_ * calc::deltaModular(bruto, ultimoBruto_, MODULO);
  ultimoBruto_ = bruto;
  return total_;
}

int64_t Quadratura::brutoParaTotal(int16_t bruto) const {
  return total_ + sinal_ * calc::deltaModular(bruto, ultimoBruto_, MODULO);
}
