// Exemplo: encoder magnetico AS5040 em quadratura (A/B + Index), lido por interrupcao.
//   J_ENC: 1 = 5V12, 2 = A -> GPIO14, 3 = B -> GPIO15, 4 = Index -> GPIO13, 5 = GND
//   Divisor 4,7k / 10k na placa (5 V -> ~3,5 V). Sem modulo: os pinos ficam em 0.
//   1024 contagens por volta (256 pulsos x 4), 1 Index por volta (zero absoluto).
//
// Validado em 27/11/2026: +-1023..1025 contagens por volta, 0 erros, Index sempre no mesmo angulo.
// Cuidados que resolveram problemas na bancada:
//   - o CSn do modulo TEM que ir ao GND (o J_ENC nao leva o CSn). Solto: A/B/I ficam em 1 ou oscilam.
//   - ima centrado no chip, a 0,5..1,5 mm. Fora do lugar: contagem anda sozinha e o Index dispara sem parar.
//   - cabo do encoder longe do cabo do motor.
//   - motor SUBINDO -> contagem DIMINUI (com DIR_INVERTIDO = true).
//   - GPIO14 e pino de boot (o ESP32 gera sinal nele no boot): nunca configure como saida.
//   - GPIO15 e strap: se B estiver alto no boot, aparece o log da ROM no serial. Normal.
// Parte 1: gire o eixo com a mao (motor solto).
// Parte 2: botao do EC11 -> 1 volta subindo e 1 descendo, compara com o esperado.
#include <Arduino.h>
#include "config_mecanica.h"
#include "pinos.h"

const long PASSOS_VOLTA = (long)PASSOS_POR_VOLTA * MICROSTEP;
const bool NIVEL_DIR_SOBE = DIR_INVERTIDO ? LOW : HIGH;

volatile long encCont = 0, encErros = 0, indexCont = 0, indexPos = 0;
volatile uint8_t encEst = 0;
const int8_t TAB[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

void IRAM_ATTR isrAB() {
  const uint8_t n = (digitalRead(PINO_AS5040_A) << 1) | digitalRead(PINO_AS5040_B);
  if (n == encEst) return;
  const int8_t d = TAB[(encEst << 2) | n];
  if (d == 0) encErros++;
  encCont += d;
  encEst = n;
}
void IRAM_ATTR isrIndex() { indexCont++; indexPos = encCont; }

long girar(bool sobe, long passos) {
  const int fimAlvo = sobe ? (FIM_INFERIOR_CONECTOR == 1 ? PINO_FIM_J_END2 : PINO_FIM_J_END1)
                           : (FIM_INFERIOR_CONECTOR == 1 ? PINO_FIM_J_END1 : PINO_FIM_J_END2);
  digitalWrite(PINO_DIR, sobe ? NIVEL_DIR_SOBE : !NIVEL_DIR_SOBE); delayMicroseconds(5);
  float v = 0.25f;
  long n = 0;
  for (; n < passos; n++) {
    if (digitalRead(fimAlvo) == LOW) { Serial.println("  fim de curso, parei"); break; }
    if (digitalRead(PINO_NFAULT) == LOW) { Serial.println("  nFAULT!"); break; }
    const unsigned per = (unsigned)(1e6f / (v * PASSOS_VOLTA));
    digitalWrite(PINO_STEP, HIGH); delayMicroseconds(3);
    digitalWrite(PINO_STEP, LOW);  delayMicroseconds(per - 3);
    if (v < 1.0f) v += 1.0f * per / 1e6f;
  }
  return n;
}

void testeMotor() {
  Serial.println("\n=== 1 volta subindo, 1 volta descendo ===");
  digitalWrite(PINO_NENBL, LOW); delay(5);
  for (int k = 0; k < 2; k++) {
    const long e0 = encCont, i0 = indexCont;
    const long p = girar(k == 0, PASSOS_VOLTA);
    delay(100);
    const float esperado = (float)p / PASSOS_VOLTA * AS5040_CONTAGENS_POR_VOLTA;
    Serial.printf("%s: %.3f volta -> encoder %+ld (esperado %.0f) | Index: %ld\n", k == 0 ? "SOBE " : "DESCE",
                  p / (float)PASSOS_VOLTA, encCont - e0, esperado, indexCont - i0);
    delay(500);
  }
  digitalWrite(PINO_NENBL, HIGH);
}

void setup() {
  pinMode(PINO_NENBL, OUTPUT); digitalWrite(PINO_NENBL, HIGH);
  pinMode(PINO_STEP, OUTPUT); digitalWrite(PINO_STEP, LOW);
  pinMode(PINO_DIR, OUTPUT);
  pinMode(PINO_NFAULT, INPUT); pinMode(PINO_EC11_BOTAO, INPUT);
  pinMode(PINO_FIM_J_END1, INPUT); pinMode(PINO_FIM_J_END2, INPUT);
  pinMode(PINO_AS5040_A, INPUT); pinMode(PINO_AS5040_B, INPUT); pinMode(PINO_AS5040_INDEX, INPUT);
  Serial.begin(115200); delay(300);
  encEst = (digitalRead(PINO_AS5040_A) << 1) | digitalRead(PINO_AS5040_B);
  attachInterrupt(PINO_AS5040_A, isrAB, CHANGE);
  attachInterrupt(PINO_AS5040_B, isrAB, CHANGE);
  attachInterrupt(PINO_AS5040_INDEX, isrIndex, RISING);
  Serial.println("\nex_as5040: gire o eixo com a mao; botao do EC11 = teste com motor");
  Serial.printf("Nivel inicial: A=%d B=%d I=%d (1 1 1 fixo = CSn solto)\n", digitalRead(PINO_AS5040_A),
                digitalRead(PINO_AS5040_B), digitalRead(PINO_AS5040_INDEX));
}

void loop() {
  static long ult = LONG_MAX, ultIdx = -1;
  static unsigned long tMostra = 0;
  static bool btnAnt = false;
  const long c = encCont, ic = indexCont;
  if ((c != ult || ic != ultIdx) && millis() - tMostra > 200) {
    tMostra = millis(); ult = c; ultIdx = ic;
    const long ang = ((c % AS5040_CONTAGENS_POR_VOLTA) + AS5040_CONTAGENS_POR_VOLTA) % AS5040_CONTAGENS_POR_VOLTA;
    Serial.printf("cont=%ld voltas=%.3f angulo=%.1f graus | Index: %ld (em %ld) | erros=%ld\n", c,
                  c / (float)AS5040_CONTAGENS_POR_VOLTA, ang * 360.0f / AS5040_CONTAGENS_POR_VOLTA, ic,
                  (long)indexPos, (long)encErros);
  }
  const bool b = digitalRead(PINO_EC11_BOTAO) == LOW;
  if (b && !btnAnt) { delay(30); if (digitalRead(PINO_EC11_BOTAO) == LOW) testeMotor(); }
  btnAnt = b;
  delay(2);
}
