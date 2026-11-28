// Vai-e-vem da guia linear entre os dois fins de curso.
//
// - O motor nasce desabilitado. O primeiro clique liga e comeca descendo ate o
//   fim de curso inferior (0 %), depois sobe ate o superior (100 %) e repete.
// - Cada batida no fim de curso para o motor DENTRO da interrupcao, da um bipe
//   rapido e inverte o sentido. As posicoes das batidas calibram o grafico em %.
// - Clique: pausa (desacelera e segura a guia). Outro clique: continua.
// - Alarmes: falha do DRV8825 (nFAULT), fim de curso nao encontrado, chave que
//   nao solta e chaves incoerentes. Um clique reconhece, outro recomeca.
#pragma once
#include <stdint.h>

enum class EstadoMov : uint8_t {
  AGUARDANDO,  // ligado, motor desabilitado, esperando o primeiro clique
  MOVENDO,     // andando ate um fim de curso
  NO_FIM,      // acabou de bater, esperando para voltar
  PAUSADO,
  ALARME,
};

enum class AlarmeMov : uint8_t {
  NENHUM,
  FALHA_DRIVER,       // nFAULT baixo: sobrecorrente ou temperatura no DRV8825
  FIM_NAO_DETECTADO,  // andou o curso maximo sem bater em nenhuma chave
  FIM_NAO_LIBEROU,    // saindo de uma chave, ela nao soltou
  FINS_INCOERENTES,   // as chaves nao batem com o sentido do movimento
};

struct StatusMov {
  EstadoMov estado;
  AlarmeMov alarme;
  bool alarmeReconhecido;  // em PAUSADO depois de um alarme: o proximo clique recomeca
  bool subindo;            // sentido atual (ou o que vai retomar)
  bool calibrado;          // ja viu os dois fins de curso
  float pct;               // 0 (embaixo) a 100 (em cima); -1 se ainda nao calibrou
  int32_t posicao;         // micropassos
  int32_t posInferior;
  int32_t posSuperior;
  uint32_t batidas;        // quantas vezes bateu nos fins de curso
  bool fimInferior;        // nivel atual das chaves (true = acionada)
  bool fimSuperior;
  bool habilitado;         // nENBL baixo
  bool encoderAusente;     // motor andou e o AS5040 nao contou nada
  bool sentidoCorrigido;   // o DIR do config estava ao contrario e foi corrigido
};

void movimento_iniciar();
// Botao: inicia / pausa / continua / reconhece alarme. Pode ser chamado de qualquer task.
void movimento_clique();
StatusMov movimento_status();
const char* movimento_textoAlarme(AlarmeMov a);
