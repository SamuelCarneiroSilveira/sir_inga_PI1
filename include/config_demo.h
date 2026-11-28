// Comportamento da demonstracao de vai-e-vem.
#pragma once
#include <stdint.h>

// Velocidade do vai-e-vem, em rotacoes por minuto do motor.
// Fuso de 1 mm/volta (medido 27/11): 60 rpm = 1 mm/s.
constexpr float VELOCIDADE_RPM = 60.0f;
// Rampa de aceleracao e desaceleracao, em voltas/s^2.
constexpr float ACELERACAO_VOLTAS_S2 = 4.0f;

// Maior curso possivel entre os fins de curso, em voltas do motor.
// Se o motor andar isso sem bater em nenhuma chave (chave solta, fio partido),
// para e da alarme. Ponha um pouco acima do curso real da guia.
constexpr float CURSO_MAX_VOLTAS = 50.0f;   // medido 27/11: curso de 41 voltas
// Depois que o curso foi medido, alarme se passar deste percentual a mais sem bater.
constexpr float FOLGA_CURSO_PCT = 10.0f;
// Ao sair de um fim de curso, a chave precisa soltar ate esta distancia.
// Se nao soltar, o sentido esta errado (ou a chave travou): para e da alarme.
// Deve ser maior que o curso diferencial da chave e menor que o sobrecurso dela.
constexpr float LIBERA_MAX_VOLTAS = 2.0f;   // medido 27/11: soltou com 0,66 a 1,4 volta

// Tempo parado no fim de curso antes de voltar.
constexpr uint32_t ESPERA_NO_FIM_MS = 150;

// true = comeca a andar sozinho ao ligar. false = espera um clique (mais seguro).
constexpr bool PARTIDA_AUTOMATICA = false;
// true = mantem o motor energizado na pausa (segura a guia contra a gravidade).
constexpr bool SEGURAR_NA_PAUSA = true;

// ---- Buzzer ----
constexpr uint32_t BIP_FIM_CURSO_MS = 40;   // "beep rapido" ao bater no fim de curso
constexpr uint32_t BIP_BOTAO_MS = 120;      // beep do botao (pausa / continua)
constexpr uint32_t BIP_ALARME_MS = 250;     // bipes repetidos enquanto houver alarme
constexpr uint32_t BIP_ALARME_PERIODO_MS = 1000;

// ---- Encoder ausente ----
// Se o motor andar isto sem o AS5040 contar nada, mostra aviso de encoder ausente.
constexpr float ENCODER_AUSENTE_VOLTAS = 2.0f;
