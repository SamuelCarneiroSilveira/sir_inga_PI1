// Leitura de encoder em quadratura (x4) pelo PCNT do ESP32, sem interrupcao do PCNT.
// O contador de 16 bits da a volta em +-MODULO (multiplo de 1024) e o software
// acumula as diferencas. Basta chamar atualizar() a cada poucos milissegundos.
//
// As unidades PCNT_UNIT_0..5 ficam livres para o FastAccelStepper (ele usa a 0).
#pragma once
#include <driver/pcnt.h>
#include <stdint.h>

class Quadratura {
 public:
  static constexpr int16_t MODULO = 30720;  // 30 x 1024

  // filtroCiclosApb: pulsos mais curtos que isto (em ciclos de 12,5 ns, max 1023) sao ignorados.
  bool iniciar(pcnt_unit_t unidade, int pinoA, int pinoB, uint16_t filtroCiclosApb, bool invertido);

  // Le o contador, acumula e devolve o total. Chamar sempre da mesma task.
  int64_t atualizar();

  // Valor bruto do registrador. Pode ser chamado de dentro de interrupcao.
  int16_t lerBruto() const;

  // Converte uma leitura bruta (feita ha pouco, por exemplo numa interrupcao)
  // para a mesma escala de atualizar(). Chamar logo depois de atualizar().
  int64_t brutoParaTotal(int16_t bruto) const;

  int64_t total() const { return total_; }

 private:
  pcnt_unit_t unidade_ = PCNT_UNIT_MAX;
  int16_t ultimoBruto_ = 0;
  int64_t total_ = 0;
  int8_t sinal_ = 1;
};
