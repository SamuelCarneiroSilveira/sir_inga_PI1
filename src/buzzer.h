// Buzzer ativo no GPIO32: basta ligar e desligar. Os bipes nao bloqueiam.
#pragma once
#include <stdint.h>

void buzzer_iniciar();
// Toca por `ms` milissegundos sem travar quem chamou. Um novo bipe substitui o anterior.
// Nao chamar de dentro de interrupcao.
void buzzer_bip(uint32_t ms);
