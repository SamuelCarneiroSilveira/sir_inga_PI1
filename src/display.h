// Tela ILI9341 240x320 (retrato) com tres telas:
//   0 = angulo do AS5040 em radianos
//   1 = posicao da guia em % (0 embaixo, 100 em cima)
//   2 = imagem do Sir Inga
#pragma once
#include "encoder_motor.h"
#include "movimento.h"

constexpr int NUM_TELAS = 3;

void display_iniciar();
// Le o ID do controlador pela MISO, imprime no serial e pisca vermelho/verde/azul.
// Roda no boot e no comando 'd' do serial.
void display_diagnostico();
void display_mostrarTela(int indice);
int display_telaAtual();
// Redesenha so o que mudou. `aviso` (pode ser nullptr) aparece no rodape em amarelo.
void display_atualizar(const StatusMov& mov, const LeituraEncoder& enc, const char* aviso);
