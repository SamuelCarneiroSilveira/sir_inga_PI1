#include "movimento.h"

#include <Arduino.h>
#include <FastAccelStepper.h>
#include <esp_task_wdt.h>
#include <soc/gpio_struct.h>

#include "buzzer.h"
#include "calculos.h"
#include "config_demo.h"
#include "config_mecanica.h"
#include "encoder_motor.h"
#include "pinos.h"

namespace {

static_assert(FIM_INFERIOR_CONECTOR == 1 || FIM_INFERIOR_CONECTOR == 2,
              "FIM_INFERIOR_CONECTOR deve ser 1 (J_END1) ou 2 (J_END2)");

constexpr int INF = 0;  // indice do fim de curso inferior (0 %)
constexpr int SUP = 1;  // indice do fim de curso superior (100 %)
constexpr const char* NOME_FIM[2] = {"INFERIOR", "SUPERIOR"};
constexpr int PINO_FIM[2] = {
    FIM_INFERIOR_CONECTOR == 1 ? PINO_FIM_J_END1 : PINO_FIM_J_END2,
    FIM_INFERIOR_CONECTOR == 1 ? PINO_FIM_J_END2 : PINO_FIM_J_END1,
};

constexpr uint32_t TICK_MS = 2;
constexpr uint32_t CONFIRMA_MS = 5;   // tempo para o RC da chave assentar antes de confirmar
constexpr uint32_t PARTIDA_MS = 30;   // tolerancia logo depois de mandar andar
constexpr int32_t ENC_VIVO_CONTAGENS = 8;

const int32_t PASSOS_CURSO_MAX = calc::voltasParaPassos(CURSO_MAX_VOLTAS, PASSOS_POR_VOLTA, MICROSTEP);
const int32_t PASSOS_LIBERA = calc::voltasParaPassos(LIBERA_MAX_VOLTAS, PASSOS_POR_VOLTA, MICROSTEP);
const int32_t PASSOS_CURSO_MIN = calc::voltasParaPassos(0.25f, PASSOS_POR_VOLTA, MICROSTEP);
const int32_t PASSOS_ENC_AUSENTE = calc::voltasParaPassos(ENCODER_AUSENTE_VOLTAS, PASSOS_POR_VOLTA, MICROSTEP);

FastAccelStepperEngine s_engine;
FastAccelStepper* s_motor = nullptr;

// ---- Compartilhado com as interrupcoes ----
volatile int32_t s_posCache = 0;     // posicao lida no ultimo tick (usada pela ISR)
volatile bool s_armado = false;      // a ISR de fim de curso so age com movimento ativo
volatile int8_t s_fimIgnorado = -1;  // chave de onde a guia esta saindo
volatile int8_t s_eventoFim = -1;    // chave que parou o motor
volatile bool s_eventoFalha = false;
volatile bool s_clique = false;

// ---- Usado so pela task de movimento ----
EstadoMov s_estado = EstadoMov::AGUARDANDO;
AlarmeMov s_alarme = AlarmeMov::NENHUM;
bool s_alarmeReconhecido = false;
bool s_habilitado = false;
int8_t s_sentido = -1;      // sinal dos passos do percurso atual
int8_t s_sinalSubir = 1;    // sinal dos passos que SOBE (aprendido na primeira batida)
bool s_orientacaoConfirmada = false;
bool s_sentidoCorrigido = false;
int32_t s_alvo = 0;         // destino do percurso: passa do fim de curso esperado, e o limite de seguranca
int32_t s_posPartida = 0;
bool s_percursoPendente = false;  // proximo percurso ja definido (depois de uma batida)
int8_t s_proxSentido = -1;
int8_t s_proxFimPartida = -1;
bool s_retomarAoParar = false;
bool s_conhecido[2] = {false, false};
int32_t s_posFim[2] = {0, 0};
uint32_t s_batidas = 0;
uint32_t s_tEstado = 0;
uint32_t s_tPartida = 0;
int8_t s_confirmando = -1;
uint32_t s_tConfirma = 0;
uint8_t s_contaLeitura[2] = {0, 0};
uint32_t s_tBipAlarme = 0;
int64_t s_encRef = 0;
int32_t s_posRefEnc = 0;
bool s_encoderAusente = false;

portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
StatusMov s_status = {};

// ------------------------------------------------------------------ ISRs

void IRAM_ATTR isrFim(void* arg) {
  const int8_t k = (int8_t)(intptr_t)arg;
  if (!s_armado || k == s_fimIgnorado) return;
  s_armado = false;
  s_eventoFim = k;  // antes do stop: quem vir o motor parado ja ve o evento
  s_motor->forceStopAndNewPosition(s_posCache);
}

void IRAM_ATTR isrFalha() {
  GPIO.out_w1ts = (1UL << PINO_NENBL);  // nENBL alto: driver desligado na hora
  s_armado = false;
  s_eventoFalha = true;
  s_motor->forceStopAndNewPosition(s_posCache);
}

// ------------------------------------------------------------------ auxiliares

bool fimAcionado(int k) { return digitalRead(PINO_FIM[k]) == LOW; }
bool calibrado() { return s_conhecido[INF] && s_conhecido[SUP]; }
int destinoDe(int8_t sentido) { return (sentido == s_sinalSubir) ? SUP : INF; }
const char* nomeSentido(int8_t sentido) { return sentido == s_sinalSubir ? "subindo" : "descendo"; }

void mudarEstado(EstadoMov e) {
  s_estado = e;
  s_tEstado = millis();
}

void habilitar() {
  if (s_habilitado) return;
  digitalWrite(PINO_NENBL, LOW);
  s_habilitado = true;
  vTaskDelay(pdMS_TO_TICKS(2));  // DRV8825: ~1 ms entre habilitar e o primeiro passo
}

void desabilitar() {
  digitalWrite(PINO_NENBL, HIGH);
  s_habilitado = false;
}

void pararAgora() {
  s_armado = false;
  if (s_motor->isRunning()) s_motor->forceStopAndNewPosition(s_motor->getCurrentPosition());
}

void entrarAlarme(AlarmeMov a) {
  pararAgora();
  if (a == AlarmeMov::FALHA_DRIVER) desabilitar();
  s_alarme = a;
  s_alarmeReconhecido = false;
  s_percursoPendente = false;
  s_retomarAoParar = false;
  mudarEstado(EstadoMov::ALARME);
  buzzer_bip(BIP_ALARME_MS);
  s_tBipAlarme = millis();
  Serial.printf("[mov] ALARME: %s\n", movimento_textoAlarme(a));
}

bool andarAte(int32_t alvo) {
  habilitar();
  s_alvo = alvo;
  s_contaLeitura[0] = s_contaLeitura[1] = 0;
  const auto r = s_motor->moveTo(alvo);
  if (r != MOVE_OK) {
    Serial.printf("[mov] ERRO: moveTo(%ld) recusado (%d)\n", (long)alvo, (int)r);
    mudarEstado(EstadoMov::PAUSADO);
    return false;
  }
  s_armado = true;  // so depois do moveTo: a ISR nunca concorre com ele
  s_tPartida = millis();
  mudarEstado(EstadoMov::MOVENDO);
  return true;
}

void iniciarPercurso(int8_t sentido, int8_t fimPartida) {
  s_percursoPendente = false;
  s_sentido = sentido;
  s_fimIgnorado = fimPartida;
  const int32_t pos = s_motor->getCurrentPosition();
  s_posPartida = pos;

  // O alvo fica alem do fim de curso esperado: se chegar nele sem bater, e alarme.
  int32_t alvo = pos + sentido * PASSOS_CURSO_MAX;
  if (calibrado()) {
    const int32_t curso = abs(s_posFim[SUP] - s_posFim[INF]);
    const int32_t folga = max((int32_t)(curso * FOLGA_CURSO_PCT / 100.0f), PASSOS_LIBERA);
    const int32_t alvoCalibrado = s_posFim[destinoDe(sentido)] + sentido * folga;
    if ((alvoCalibrado - pos) * sentido > 0) alvo = alvoCalibrado;
  }
  Serial.printf("[mov] %s ate o fim %s (pos %ld -> limite %ld)\n", nomeSentido(sentido),
                NOME_FIM[destinoDe(sentido)], (long)pos, (long)alvo);
  andarAte(alvo);
}

// Primeiro clique, ou depois de um alarme: recalibra do zero.
void comecar() {
  s_conhecido[INF] = s_conhecido[SUP] = false;
  s_alarme = AlarmeMov::NENHUM;
  s_alarmeReconhecido = false;
  s_eventoFim = -1;
  s_confirmando = -1;
  s_eventoFalha = false;
  s_retomarAoParar = false;

  if (digitalRead(PINO_NFAULT) == LOW) {
    entrarAlarme(AlarmeMov::FALHA_DRIVER);
    return;
  }
  const bool inf = fimAcionado(INF);
  const bool sup = fimAcionado(SUP);
  if (inf && sup) {
    entrarAlarme(AlarmeMov::FINS_INCOERENTES);
    return;
  }
  s_motor->setCurrentPosition(0);
  s_posRefEnc = 0;
  s_encRef = encoder_motor_ler().contagens;
  s_encoderAusente = false;

  if (inf) {
    iniciarPercurso(s_sinalSubir, INF);  // ja esta embaixo: sobe
  } else if (sup) {
    iniciarPercurso(-s_sinalSubir, SUP);  // ja esta em cima: desce
  } else {
    iniciarPercurso(-s_sinalSubir, -1);  // desce procurando o 0 %
  }
}

void retomar() {
  s_retomarAoParar = false;
  if (digitalRead(PINO_NFAULT) == LOW) {
    entrarAlarme(AlarmeMov::FALHA_DRIVER);
    return;
  }
  if (s_percursoPendente) {
    iniciarPercurso(s_proxSentido, s_proxFimPartida);
  } else {
    Serial.printf("[mov] continua %s\n", nomeSentido(s_sentido));
    andarAte(s_alvo);
  }
}

// Chamado com o motor ja parado e a chave confirmada.
void registrarBatida(int k) {
  if (k != destinoDe(s_sentido)) {
    if (!s_orientacaoConfirmada) {
      // Primeira batida no fim "errado": o DIR do config esta ao contrario. Corrige e segue.
      s_sinalSubir = -s_sinalSubir;
      s_sentidoCorrigido = true;
      Serial.printf("[mov] AVISO: bateu no fim %s indo para o outro lado. Sentido corrigido; "
                    "ajuste DIR_INVERTIDO (ou FIM_INFERIOR_CONECTOR) em config_mecanica.h\n",
                    NOME_FIM[k]);
    } else {
      entrarAlarme(AlarmeMov::FINS_INCOERENTES);
      return;
    }
  }
  s_orientacaoConfirmada = true;

  const int32_t pos = s_motor->getCurrentPosition();
  s_posFim[k] = pos;
  s_conhecido[k] = true;
  s_batidas++;
  buzzer_bip(BIP_FIM_CURSO_MS);

  if (calibrado()) {
    const int32_t curso = (s_posFim[SUP] - s_posFim[INF]) * s_sinalSubir;
    if (curso < PASSOS_CURSO_MIN) {
      entrarAlarme(AlarmeMov::FINS_INCOERENTES);
      return;
    }
    Serial.printf("[mov] bateu no fim %s (pos %ld). Curso: %ld passos = %.2f voltas\n", NOME_FIM[k],
                  (long)pos, (long)curso, (float)curso / (PASSOS_POR_VOLTA * MICROSTEP));
  } else {
    Serial.printf("[mov] bateu no fim %s (pos %ld). Calibrando...\n", NOME_FIM[k], (long)pos);
  }

  s_percursoPendente = true;
  s_proxSentido = -s_sentido;
  s_proxFimPartida = k;
  if (s_estado == EstadoMov::MOVENDO) mudarEstado(EstadoMov::NO_FIM);
  // Se estava pausando, continua pausado: o proximo clique ja sai no sentido certo.
}

void tratarClique() {
  switch (s_estado) {
    case EstadoMov::AGUARDANDO:
      Serial.println("[mov] inicio");
      comecar();
      break;
    case EstadoMov::MOVENDO:
      s_motor->stopMove();  // desacelera; os fins de curso continuam armados ate parar
      s_retomarAoParar = false;
      mudarEstado(EstadoMov::PAUSADO);
      Serial.println("[mov] pausa");
      break;
    case EstadoMov::NO_FIM:
      s_retomarAoParar = false;
      mudarEstado(EstadoMov::PAUSADO);
      Serial.println("[mov] pausa");
      break;
    case EstadoMov::PAUSADO:
      if (s_alarmeReconhecido) {
        Serial.println("[mov] recomeca depois do alarme");
        comecar();
      } else if (s_motor->isRunning()) {
        s_retomarAoParar = !s_retomarAoParar;  // ainda desacelerando: continua quando parar
      } else {
        retomar();
      }
      break;
    case EstadoMov::ALARME:
      if (s_alarme == AlarmeMov::FALHA_DRIVER && digitalRead(PINO_NFAULT) == LOW) {
        Serial.println("[mov] nFAULT ainda baixo: alarme mantido");
        break;
      }
      s_alarmeReconhecido = true;
      mudarEstado(EstadoMov::PAUSADO);
      Serial.println("[mov] alarme reconhecido. Clique de novo para recomecar");
      break;
  }
}

void verificarEncoder(bool rodando, int32_t pos) {
  if (!rodando) return;
  const int64_t enc = encoder_motor_ler().contagens;
  const int64_t dEnc = enc - s_encRef;
  if (dEnc >= ENC_VIVO_CONTAGENS || dEnc <= -ENC_VIVO_CONTAGENS) {
    s_encRef = enc;
    s_posRefEnc = pos;
    if (s_encoderAusente) Serial.println("[mov] AS5040 voltou a contar");
    s_encoderAusente = false;
  } else if (!s_encoderAusente && abs(pos - s_posRefEnc) > PASSOS_ENC_AUSENTE) {
    s_encoderAusente = true;
    Serial.println("[mov] AVISO: motor girou e o AS5040 nao contou. Encoder ausente?");
  }
}

void passo() {
  const uint32_t agora = millis();
  const bool rodando = s_motor->isRunning();
  const int32_t pos = s_posCache;

  // 1) Falha do DRV8825 (so vale com o driver habilitado)
  bool falha = false;
  if (s_eventoFalha) {
    s_eventoFalha = false;
    falha = s_habilitado;
  }
  if (s_habilitado && digitalRead(PINO_NFAULT) == LOW) falha = true;
  if (falha) {
    if (s_estado == EstadoMov::ALARME && s_alarme == AlarmeMov::FALHA_DRIVER) {
      desabilitar();
    } else {
      entrarAlarme(AlarmeMov::FALHA_DRIVER);
    }
  }

  // 2) Evento da ISR de fim de curso: confirma depois de alguns ms
  const int8_t ev = s_eventoFim;
  if (ev >= 0) {
    s_eventoFim = -1;
    if (s_confirmando < 0) {
      s_confirmando = ev;
      s_tConfirma = agora;
    }
  }
  if (s_confirmando >= 0) {
    if (agora - s_tConfirma < CONFIRMA_MS) return;
    const int k = s_confirmando;
    s_confirmando = -1;
    if (s_estado == EstadoMov::ALARME) return;
    if (fimAcionado(k)) {
      registrarBatida(k);
    } else {
      Serial.printf("[mov] ruido no fim %s ignorado\n", NOME_FIM[k]);
      if (s_estado == EstadoMov::MOVENDO) andarAte(s_alvo);
    }
    return;
  }

  // 3) Protecoes com o motor andando
  if (s_armado) {
    // Reserva da interrupcao: chave lida em nivel baixo em 2 ticks seguidos.
    for (int k = 0; k < 2; ++k) {
      if (k == s_fimIgnorado || !fimAcionado(k)) {
        s_contaLeitura[k] = 0;
        continue;
      }
      if (++s_contaLeitura[k] >= 2) {
        s_armado = false;
        s_eventoFim = (int8_t)k;
        s_motor->forceStopAndNewPosition(s_motor->getCurrentPosition());
        Serial.printf("[mov] fim %s pego pela leitura periodica\n", NOME_FIM[k]);
        return;
      }
    }
    // Saindo de uma chave: ela tem que soltar logo.
    const int8_t ig = s_fimIgnorado;
    if (ig >= 0 && fimAcionado(ig) && abs(pos - s_posPartida) > PASSOS_LIBERA) {
      if (!s_orientacaoConfirmada) {
        s_sinalSubir = -s_sinalSubir;  // provavelmente o DIR esta ao contrario
        s_sentidoCorrigido = true;
      }
      Serial.printf("[mov] fim %s nao soltou. Verifique DIR_INVERTIDO e FIM_INFERIOR_CONECTOR\n",
                    NOME_FIM[ig]);
      entrarAlarme(AlarmeMov::FIM_NAO_LIBEROU);
      return;
    }
  }

  verificarEncoder(rodando, pos);

  // 4) Maquina de estados
  switch (s_estado) {
    case EstadoMov::MOVENDO:
      if (!rodando && (agora - s_tPartida) > PARTIDA_MS) {
        if (s_eventoFim >= 0) break;  // a ISR acabou de parar: trata no proximo tick
        Serial.printf("[mov] chegou ao limite (%ld) sem bater no fim %s\n", (long)s_alvo,
                      NOME_FIM[destinoDe(s_sentido)]);
        entrarAlarme(AlarmeMov::FIM_NAO_DETECTADO);
      }
      break;
    case EstadoMov::NO_FIM:
      if (agora - s_tEstado >= ESPERA_NO_FIM_MS) iniciarPercurso(s_proxSentido, s_proxFimPartida);
      break;
    case EstadoMov::PAUSADO:
      if (!rodando && s_eventoFim < 0) {
        s_armado = false;
        if (s_retomarAoParar) {
          retomar();
        } else if (!SEGURAR_NA_PAUSA && s_habilitado) {
          desabilitar();
        }
      }
      break;
    case EstadoMov::ALARME:
      if (agora - s_tBipAlarme >= BIP_ALARME_PERIODO_MS) {
        buzzer_bip(BIP_ALARME_MS);
        s_tBipAlarme = agora;
      }
      break;
    case EstadoMov::AGUARDANDO:
      if (PARTIDA_AUTOMATICA && agora > 2000) {
        Serial.println("[mov] partida automatica");
        comecar();
      }
      break;
  }

  // 5) Botao
  if (s_clique) {
    s_clique = false;
    tratarClique();
  }
}

void publicar() {
  StatusMov st;
  st.estado = s_estado;
  st.alarme = s_alarme;
  st.alarmeReconhecido = s_alarmeReconhecido;
  const int8_t sentido = s_percursoPendente ? s_proxSentido : s_sentido;
  st.subindo = (sentido == s_sinalSubir);
  st.calibrado = calibrado();
  st.posicao = s_posCache;
  st.pct = st.calibrado ? calc::posicaoParaPct(st.posicao, s_posFim[INF], s_posFim[SUP]) : -1.0f;
  st.posInferior = s_posFim[INF];
  st.posSuperior = s_posFim[SUP];
  st.batidas = s_batidas;
  st.fimInferior = fimAcionado(INF);
  st.fimSuperior = fimAcionado(SUP);
  st.habilitado = s_habilitado;
  st.encoderAusente = s_encoderAusente;
  st.sentidoCorrigido = s_sentidoCorrigido;

  portENTER_CRITICAL(&s_mux);
  s_status = st;
  portEXIT_CRITICAL(&s_mux);
}

void tarefa(void*) {
  esp_task_wdt_add(nullptr);
  TickType_t t = xTaskGetTickCount();
  for (;;) {
    vTaskDelayUntil(&t, pdMS_TO_TICKS(TICK_MS));
    esp_task_wdt_reset();
    encoder_motor_atualizar();
    s_posCache = s_motor->getCurrentPosition();
    passo();
    publicar();
  }
}

}  // namespace

void movimento_iniciar() {
  // O motor ja nasce desabilitado (pull-up R64); garante o nivel antes de virar saida.
  digitalWrite(PINO_NENBL, HIGH);
  pinMode(PINO_NENBL, OUTPUT);
  pinMode(PINO_NFAULT, INPUT);      // pull-up R65 na placa
  pinMode(PINO_FIM[INF], INPUT);    // GPIO34/39: so entrada, pull-up externo
  pinMode(PINO_FIM[SUP], INPUT);

  // Task do FastAccelStepper, a nossa e as interrupcoes ficam todas no nucleo 1.
  s_engine.init(1);
  s_motor = s_engine.stepperConnectToPin(PINO_STEP);
  if (s_motor == nullptr) {
    Serial.println("[mov] ERRO: FastAccelStepper nao conectou no GPIO25. Motor desativado.");
    return;
  }
  s_motor->setDirectionPin(PINO_DIR, !DIR_INVERTIDO, 20);  // DRV8825 pede >= 650 ns
  s_motor->setAutoEnable(false);  // o nENBL e controlado aqui, nao pela biblioteca
  s_motor->setSpeedInHz(calc::rpmParaPassosPorSegundo(VELOCIDADE_RPM, PASSOS_POR_VOLTA, MICROSTEP));
  s_motor->setAcceleration(calc::voltasParaPassos(ACELERACAO_VOLTAS_S2, PASSOS_POR_VOLTA, MICROSTEP));
  s_motor->setCurrentPosition(0);

  attachInterruptArg(digitalPinToInterrupt(PINO_FIM[INF]), isrFim, (void*)(intptr_t)INF, FALLING);
  attachInterruptArg(digitalPinToInterrupt(PINO_FIM[SUP]), isrFim, (void*)(intptr_t)SUP, FALLING);
  attachInterrupt(digitalPinToInterrupt(PINO_NFAULT), isrFalha, FALLING);

  Serial.printf("[mov] %u micropassos/s, curso max %ld passos, fim inferior no J_END%d\n",
                (unsigned)calc::rpmParaPassosPorSegundo(VELOCIDADE_RPM, PASSOS_POR_VOLTA, MICROSTEP),
                (long)PASSOS_CURSO_MAX, FIM_INFERIOR_CONECTOR);

  xTaskCreatePinnedToCore(tarefa, "movimento", 4096, nullptr, 5, nullptr, 1);
}

void movimento_clique() { s_clique = true; }

StatusMov movimento_status() {
  portENTER_CRITICAL(&s_mux);
  const StatusMov copia = s_status;
  portEXIT_CRITICAL(&s_mux);
  return copia;
}

const char* movimento_textoAlarme(AlarmeMov a) {
  switch (a) {
    case AlarmeMov::FALHA_DRIVER: return "Falha no DRV8825 (nFAULT)";
    case AlarmeMov::FIM_NAO_DETECTADO: return "Fim de curso nao encontrado";
    case AlarmeMov::FIM_NAO_LIBEROU: return "Fim de curso nao soltou";
    case AlarmeMov::FINS_INCOERENTES: return "Fins de curso incoerentes";
    case AlarmeMov::NENHUM: break;
  }
  return "";
}
