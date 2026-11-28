#include "buzzer.h"

#include <Arduino.h>
#include <esp_timer.h>

#include "pinos.h"

static esp_timer_handle_t s_timer = nullptr;

static void desligar(void*) { digitalWrite(PINO_BUZZER, LOW); }

void buzzer_iniciar() {
  digitalWrite(PINO_BUZZER, LOW);
  pinMode(PINO_BUZZER, OUTPUT);
  const esp_timer_create_args_t args = {
      .callback = &desligar,
      .arg = nullptr,
      .dispatch_method = ESP_TIMER_TASK,
      .name = "buzzer",
      .skip_unhandled_events = true,
  };
  esp_timer_create(&args, &s_timer);
}

void buzzer_bip(uint32_t ms) {
  if (s_timer == nullptr || ms == 0) return;
  esp_timer_stop(s_timer);  // ignora erro se nao estava rodando
  digitalWrite(PINO_BUZZER, HIGH);
  esp_timer_start_once(s_timer, (uint64_t)ms * 1000ULL);
}
