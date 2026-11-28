// Mapa de pinos da placa Sir Inga (netlist do PCB de 14/11/2026).
// Nao mude sem mudar o hardware.
#pragma once

// ---- Motor: DRV8825 (U4) ----
constexpr int PINO_STEP = 25;    // borda de subida = 1 micropasso
constexpr int PINO_DIR = 26;
constexpr int PINO_NENBL = 27;   // BAIXO = motor habilitado (pull-up R64 na placa)
constexpr int PINO_NFAULT = 33;  // BAIXO = falha (dreno aberto, pull-up R65)

// ---- Encoder magnetico AS5040 no J_ENC (divisores 4,7k/10k: ausente = 0) ----
constexpr int PINO_AS5040_A = 14;      // nunca configurar como saida
constexpr int PINO_AS5040_B = 15;
constexpr int PINO_AS5040_INDEX = 13;

// ---- Encoder rotativo EC11 (SW3), pull-ups e RC na placa ----
constexpr int PINO_EC11_A = 22;
constexpr int PINO_EC11_B = 21;
constexpr int PINO_EC11_BOTAO = 36;    // so entrada, BAIXO = pressionado

// ---- Fins de curso (chave NA para GND, pull-up + RC na placa) ----
constexpr int PINO_FIM_J_END1 = 39;    // so entrada, BAIXO = acionado
constexpr int PINO_FIM_J_END2 = 34;    // so entrada, BAIXO = acionado

// ---- Buzzer ativo (Q1) e LEDs ----
constexpr int PINO_BUZZER = 32;        // ALTO = toca
constexpr int PINO_LED1 = 4;           // ALTO = aceso
constexpr int PINO_LED2 = 2;           // ALTO = aceso (precisa estar baixo no boot)

// A tela usa os pinos 18, 19, 23, 5, 17 e 16 (definidos no platformio.ini).
