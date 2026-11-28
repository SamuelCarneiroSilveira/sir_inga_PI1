// Exemplo: homing e medida do curso com os fins de curso (sem biblioteca, rampa simples).
//   1) sobe ate o fim de curso de cima e recua ate a chave soltar
//   2) desce ate o fim de curso de baixo, mede o curso e recua ate soltar
// Um ciclo por reset (aperte EN para repetir).
//
// Medido em 27/11/2026: curso entre as chaves = 41 voltas = 41 mm (fuso 1 mm/volta);
// a chave precisa de 0,7 a 1,4 volta de recuo para soltar (curso diferencial da alavanca).
#include <Arduino.h>
#include "config_mecanica.h"
#include "pinos.h"

const int PINO_FIM_BAIXO = FIM_INFERIOR_CONECTOR == 1 ? PINO_FIM_J_END1 : PINO_FIM_J_END2;
const int PINO_FIM_CIMA  = FIM_INFERIOR_CONECTOR == 1 ? PINO_FIM_J_END2 : PINO_FIM_J_END1;
const bool NIVEL_DIR_SOBE = DIR_INVERTIDO ? LOW : HIGH;
const long PASSOS_VOLTA = (long)PASSOS_POR_VOLTA * MICROSTEP;
const float MM_POR_VOLTA = 1.0f;

const float VEL_INICIAL = 0.5f, VEL_MAX = 2.0f, ACEL = 2.0f;   // voltas/s e voltas/s^2
const float VEL_RECUO = 0.5f;
const long LIMITE_CURSO = 60 * PASSOS_VOLTA;   // seguranca
const long LIMITE_RECUO = 5 * PASSOS_VOLTA;

bool acionado(int p) { return digitalRead(p) == LOW; }
bool falha() { return digitalRead(PINO_NFAULT) == LOW; }
const char* nome(int p) { return p == PINO_FIM_CIMA ? "CIMA" : "BAIXO"; }

// Move ate 'alvo' acionar (ou soltar, se ateSoltar). Para se o OUTRO fim acionar. -1 = erro.
long mover(bool sobe, int alvo, bool ateSoltar, long limite, float vmax) {
  const int outro = alvo == PINO_FIM_CIMA ? PINO_FIM_BAIXO : PINO_FIM_CIMA;
  digitalWrite(PINO_DIR, sobe ? NIVEL_DIR_SOBE : !NIVEL_DIR_SOBE);
  delayMicroseconds(5);
  float v = min(VEL_INICIAL, vmax);
  int conf = 0;
  for (long n = 0; n < limite; n++) {
    if (falha()) { Serial.printf("  nFAULT no passo %ld!\n", n); return -1; }
    const bool a = acionado(alvo);
    if (ateSoltar ? !a : a) { if (++conf >= (ateSoltar ? 20 : 2)) return n; } else conf = 0;
    if (!ateSoltar && acionado(outro)) { Serial.printf("  Fim ERRADO (%s): DIR_INVERTIDO?\n", nome(outro)); return -1; }
    const unsigned per = (unsigned)(1e6f / (v * PASSOS_VOLTA));
    digitalWrite(PINO_STEP, HIGH); delayMicroseconds(3);
    digitalWrite(PINO_STEP, LOW);  delayMicroseconds(per - 3);
    if (v < vmax) v = min(vmax, v + ACEL * per / 1e6f);
  }
  Serial.println("  Limite de passos sem chegar!");
  return -1;
}

long irEsoltar(bool sobe, int alvo) {
  Serial.printf("Indo ate o fim de %s...\n", nome(alvo));
  const long n = mover(sobe, alvo, false, LIMITE_CURSO, VEL_MAX);
  if (n < 0) return -1;
  Serial.printf("  chegou apos %.2f voltas\n", n / (float)PASSOS_VOLTA);
  delay(300);
  const long r = mover(!sobe, alvo, true, LIMITE_RECUO, VEL_RECUO);
  if (r < 0) return -1;
  Serial.printf("  chave soltou apos recuar %.2f voltas\n", r / (float)PASSOS_VOLTA);
  return n;
}

void setup() {
  pinMode(PINO_NENBL, OUTPUT); digitalWrite(PINO_NENBL, HIGH);
  pinMode(PINO_STEP, OUTPUT); digitalWrite(PINO_STEP, LOW);
  pinMode(PINO_DIR, OUTPUT);
  pinMode(PINO_NFAULT, INPUT); pinMode(PINO_FIM_J_END1, INPUT); pinMode(PINO_FIM_J_END2, INPUT);
  Serial.begin(115200); delay(300);
  Serial.println("\nex_curso: homing e medida do curso. Comeca em 3 s...");
  if (acionado(PINO_FIM_BAIXO) && acionado(PINO_FIM_CIMA)) { Serial.println("Os dois acionados?!"); return; }
  delay(3000);
  digitalWrite(PINO_NENBL, LOW); delay(2);
  bool ok = true;
  if (acionado(PINO_FIM_CIMA)) ok = mover(false, PINO_FIM_CIMA, true, LIMITE_RECUO, VEL_RECUO) >= 0;
  else ok = irEsoltar(true, PINO_FIM_CIMA) >= 0;
  if (ok) {
    delay(500);
    const long curso = irEsoltar(false, PINO_FIM_BAIXO);
    if (curso >= 0) {
      const float voltas = curso / (float)PASSOS_VOLTA;
      Serial.printf("\nCURSO: %ld passos = %.2f voltas = %.1f mm\n", curso, voltas, voltas * MM_POR_VOLTA);
    }
  }
  digitalWrite(PINO_NENBL, HIGH);
  Serial.println("Motor desabilitado. Aperte EN para repetir.");
}

void loop() {}
