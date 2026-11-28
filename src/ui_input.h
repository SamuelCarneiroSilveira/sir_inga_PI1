// Encoder rotativo EC11 (giro) e o botao dele.
#pragma once
#include <stdint.h>

enum class EventoUi : uint8_t { GIRO_HORARIO, GIRO_ANTI_HORARIO, CLIQUE };

// Cria a task de leitura (5 ms). O bipe do botao sai daqui, na hora do aperto.
void ui_input_iniciar();
// Pega o proximo evento, se houver. Nao bloqueia.
bool ui_input_proximo(EventoUi* evento);
