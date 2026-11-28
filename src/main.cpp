// Sir Inga - firmware de demonstracao
//
// A guia linear sobe e desce em looping entre os dois fins de curso, com um
// bipe rapido a cada batida. A tela tem tres paginas (gire o EC11 para trocar):
//   0 = angulo do eixo do motor (AS5040) em radianos
//   1 = posicao da guia em % (0 embaixo, 100 em cima)
//   2 = imagem do Sir Inga
// Aperte o botao do EC11: bipe + pausa. Aperte de novo: bipe + continua.
//
// Serial 115200 (J_UART): 'h' mostra os comandos de bancada.
#include <Arduino.h>
#include <esp_system.h>
#include <esp_task_wdt.h>

#include "buzzer.h"
#include "calculos.h"
#include "config_demo.h"
#include "display.h"
#include "encoder_motor.h"
#include "movimento.h"
#include "pinos.h"
#include "ui_input.h"

static const char* s_avisoReset = nullptr;

static const char* NOME_ESTADO[] = {"AGUARDANDO", "MOVENDO", "NO_FIM", "PAUSADO", "ALARME"};

static const char* textoReset(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON: return "liga/desliga";
    case ESP_RST_EXT: return "pino EN";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "PANICO (excecao)";
    case ESP_RST_INT_WDT: return "WATCHDOG de interrupcao";
    case ESP_RST_TASK_WDT: return "WATCHDOG de task";
    case ESP_RST_WDT: return "WATCHDOG";
    case ESP_RST_BROWNOUT: return "QUEDA DE TENSAO (brownout)";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    default: return "desconhecido";
  }
}

static bool resetInesperado(esp_reset_reason_t r) {
  return r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT ||
         r == ESP_RST_BROWNOUT;
}

static void imprimirAjuda() {
  Serial.println(
      "Comandos (serial 115200):\n"
      "  h  esta ajuda\n"
      "  p  mesmo que apertar o botao (inicia / pausa / continua / reconhece alarme)\n"
      "  t  proxima tela\n"
      "  s  status (estado, posicao, fins de curso, encoder)\n"
      "  d  diagnostico da tela (le o ID do ILI9341 e pisca RGB)\n"
      "  b  bipe");
}

static void imprimirStatus() {
  const StatusMov st = movimento_status();
  const LeituraEncoder enc = encoder_motor_ler();
  Serial.printf("estado=%s%s alarme='%s' habilitado=%d sentido=%s\n", NOME_ESTADO[(int)st.estado],
                st.alarmeReconhecido ? "(depois de alarme)" : "", movimento_textoAlarme(st.alarme),
                st.habilitado, st.subindo ? "sobe" : "desce");
  Serial.printf("pos=%ld passos  pct=%.1f  inferior=%ld superior=%ld calibrado=%d batidas=%lu\n",
                (long)st.posicao, st.pct, (long)st.posInferior, (long)st.posSuperior, st.calibrado,
                (unsigned long)st.batidas);
  Serial.printf("fim inferior=%s  fim superior=%s  sentido corrigido=%d\n",
                st.fimInferior ? "ACIONADO" : "solto", st.fimSuperior ? "ACIONADO" : "solto",
                st.sentidoCorrigido);
  Serial.printf("AS5040: contagens=%lld  angulo=%.4f rad  index=%s (%lu)  ausente=%d\n",
                (long long)enc.contagens, enc.rad, enc.indexVisto ? "visto" : "nao visto",
                (unsigned long)enc.indexes, st.encoderAusente);
}

static void clique() {
  s_avisoReset = nullptr;  // o usuario ja viu o aviso de reset
  movimento_clique();
}

static void trocarTela(int passos) {
  display_mostrarTela(calc::proximaTela(display_telaAtual(), passos, NUM_TELAS));
}

static void lerSerial() {
  while (Serial.available() > 0) {
    switch (Serial.read()) {
      case 'h':
      case '?': imprimirAjuda(); break;
      case 'p':
        buzzer_bip(BIP_BOTAO_MS);
        clique();
        break;
      case 't': trocarTela(1); break;
      case 's': imprimirStatus(); break;
      case 'd': display_diagnostico(); break;
      case 'b': buzzer_bip(BIP_BOTAO_MS); break;
      default: break;
    }
  }
}

// LED1: guia andando. LED2: aceso na pausa, pisca rapido no alarme e devagar esperando o inicio.
static void atualizarLeds(const StatusMov& st, uint32_t agora) {
  const bool andando = st.estado == EstadoMov::MOVENDO || st.estado == EstadoMov::NO_FIM;
  bool led2 = false;
  switch (st.estado) {
    case EstadoMov::PAUSADO: led2 = true; break;
    case EstadoMov::ALARME: led2 = (agora / 125) % 2; break;
    case EstadoMov::AGUARDANDO: led2 = (agora / 500) % 2; break;
    default: break;
  }
  digitalWrite(PINO_LED1, andando ? HIGH : LOW);
  digitalWrite(PINO_LED2, led2 ? HIGH : LOW);
}

void setup() {
  // Motor desabilitado antes de qualquer coisa (nENBL alto).
  digitalWrite(PINO_NENBL, HIGH);
  pinMode(PINO_NENBL, OUTPUT);
  digitalWrite(PINO_LED1, LOW);
  pinMode(PINO_LED1, OUTPUT);
  digitalWrite(PINO_LED2, LOW);
  pinMode(PINO_LED2, OUTPUT);
  buzzer_iniciar();

  Serial.begin(115200);
  delay(50);
  const esp_reset_reason_t motivo = esp_reset_reason();
  Serial.printf("\n=== Sir Inga: demo vai-e-vem ===\nreset por: %s\n", textoReset(motivo));
  if (resetInesperado(motivo)) {
    s_avisoReset = "reset inesperado! motor parado";
    Serial.println("AVISO: reset inesperado. O motor fica desabilitado ate o clique.");
  }

  // Watchdog de tasks: 5 s e reinicia o chip se alguma task travar.
  esp_task_wdt_init(5, true);

  display_iniciar();
  encoder_motor_iniciar();
  movimento_iniciar();
  ui_input_iniciar();
  enableLoopWDT();

  imprimirAjuda();
  buzzer_bip(60);  // sinal de vida
}

void loop() {
  EventoUi ev;
  while (ui_input_proximo(&ev)) {
    switch (ev) {
      case EventoUi::GIRO_HORARIO: trocarTela(1); break;
      case EventoUi::GIRO_ANTI_HORARIO: trocarTela(-1); break;
      case EventoUi::CLIQUE: clique(); break;
    }
  }
  lerSerial();

  static uint32_t tTela = 0;
  const uint32_t agora = millis();
  if (agora - tTela >= 40) {  // ~25 quadros/s
    tTela = agora;
    const StatusMov st = movimento_status();
    display_atualizar(st, encoder_motor_ler(), s_avisoReset);
    atualizarLeds(st, agora);
  }
  delay(2);
}
