#include "ui_input.h"

#include <Arduino.h>
#include <esp_task_wdt.h>

#include "buzzer.h"
#include "calculos.h"
#include "config_demo.h"
#include "config_mecanica.h"
#include "pinos.h"
#include "quadratura.h"

static constexpr uint32_t PERIODO_MS = 5;
static constexpr uint32_t DEBOUNCE_MS = 25;

static Quadratura s_quad;
static QueueHandle_t s_fila = nullptr;

static void enviar(EventoUi e) { xQueueSend(s_fila, &e, 0); }  // fila cheia: descarta

static void tarefa(void*) {
  esp_task_wdt_add(nullptr);
  int32_t resto = 0;
  int64_t ultimoTotal = 0;
  bool estavel = HIGH;  // HIGH = solto
  bool anterior = HIGH;
  uint32_t tMudou = millis();
  TickType_t t = xTaskGetTickCount();

  for (;;) {
    vTaskDelayUntil(&t, pdMS_TO_TICKS(PERIODO_MS));
    esp_task_wdt_reset();

    // ---- Giro ----
    const int64_t total = s_quad.atualizar();
    const int32_t novas = (int32_t)(total - ultimoTotal);
    ultimoTotal = total;
    int32_t cliques = calc::contagensParaDetentes(&resto, novas, EC11_CONTAGENS_POR_DETENTE);
    for (; cliques > 0; --cliques) enviar(EventoUi::GIRO_HORARIO);
    for (; cliques < 0; ++cliques) enviar(EventoUi::GIRO_ANTI_HORARIO);

    // ---- Botao (o RC da placa ja limpa a maior parte do bounce) ----
    const bool agora = digitalRead(PINO_EC11_BOTAO);
    const uint32_t ms = millis();
    if (agora != anterior) {
      anterior = agora;
      tMudou = ms;
    } else if (agora != estavel && (ms - tMudou) >= DEBOUNCE_MS) {
      estavel = agora;
      if (estavel == LOW) {  // acabou de apertar
        buzzer_bip(BIP_BOTAO_MS);
        enviar(EventoUi::CLIQUE);
      }
    }
  }
}

void ui_input_iniciar() {
  pinMode(PINO_EC11_BOTAO, INPUT);  // GPIO36: so entrada, pull-up R59 na placa
  // Filtro maximo (12,8 us): o EC11 e lento e a placa ja tem RC.
  s_quad.iniciar(PCNT_UNIT_7, PINO_EC11_A, PINO_EC11_B, 1023, EC11_INVERTIDO);
  s_fila = xQueueCreate(16, sizeof(EventoUi));
  xTaskCreatePinnedToCore(tarefa, "ui_input", 3072, nullptr, 2, nullptr, 1);
}

bool ui_input_proximo(EventoUi* evento) {
  return s_fila != nullptr && xQueueReceive(s_fila, evento, 0) == pdTRUE;
}
