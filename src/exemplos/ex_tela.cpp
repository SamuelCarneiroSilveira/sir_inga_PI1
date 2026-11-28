// Exemplo: tela 2,8" com TFT_eSPI (a configuracao toda esta nos build_flags do platformio.ini).
//   CS = GPIO5, RST = GPIO16, DC = GPIO17, MOSI = GPIO23, SCK = GPIO18, MISO = GPIO19.
//   Backlight fixo no 5V12. Touch e SD sem ligacao.
//   O modulo deste lote e nativo em paisagem (ILI9342_DRIVER) e tem vermelho/azul trocados
//   (TFT_RGB_ORDER=1). TELA_ROTACAO (config_mecanica.h) deixa em pe; de ponta-cabeca -> troque 1 por 3.
// Mostra: diagnostico (modo 0x0A = 9C -> SPI ok), RGB, imagem do Sir Inga, EC11 movendo uma barra.
#include <Arduino.h>
#include <TFT_eSPI.h>
#include "config_mecanica.h"
#include "imagem_sir_inga.h"
#include "pinos.h"

TFT_eSPI tft;

void setup() {
  pinMode(PINO_NENBL, OUTPUT); digitalWrite(PINO_NENBL, HIGH);
  pinMode(PINO_BUZZER, OUTPUT); digitalWrite(PINO_BUZZER, LOW);
  pinMode(PINO_EC11_A, INPUT); pinMode(PINO_EC11_B, INPUT); pinMode(PINO_EC11_BOTAO, INPUT);
  Serial.begin(115200); delay(300);
  tft.init();
  tft.setRotation(TELA_ROTACAO);
  const uint8_t modo = tft.readcommand8(0x0A, 1);
  Serial.printf("\nex_tela: %dx%d, modo 0x0A = %02X %s\n", tft.width(), tft.height(), modo,
                modo == 0x9C ? "(tela responde)" : "(sem resposta: confira CS/DC/RST/SCK/MOSI/MISO)");

  const uint16_t cores[] = {TFT_RED, TFT_GREEN, TFT_BLUE};
  const char* nomes[] = {"VERMELHO", "VERDE", "AZUL"};
  for (int i = 0; i < 3; i++) { tft.fillScreen(cores[i]); Serial.printf("Tela: %s\n", nomes[i]); delay(600); }

  tft.fillScreen(TFT_BLACK);
  tft.setSwapBytes(true);
  tft.pushImage((tft.width() - IMG_SIR_INGA_LARGURA) / 2, 0, IMG_SIR_INGA_LARGURA, IMG_SIR_INGA_ALTURA, IMG_SIR_INGA);
  tft.setSwapBytes(false);
  tft.drawRect(0, 0, tft.width(), tft.height(), TFT_WHITE);   // borda: confere se pega a tela toda
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("Gire o EC11", 10, IMG_SIR_INGA_ALTURA + 8, 2);
}

void loop() {
  static uint8_t est = (digitalRead(PINO_EC11_A) << 1) | digitalRead(PINO_EC11_B);
  static const int8_t TAB[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
  static long cont = 0, ult = LONG_MIN;
  static bool btnAnt = false;
  const uint8_t n = (digitalRead(PINO_EC11_A) << 1) | digitalRead(PINO_EC11_B);
  if (n != est) { cont += TAB[(est << 2) | n]; est = n; }
  const long pos = cont / 4;
  if (pos != ult && n == 0b11) {
    ult = pos;
    const int y = IMG_SIR_INGA_ALTURA + 30;
    const int passo = (tft.width() - 30) / 20;
    tft.fillRect(2, y, tft.width() - 4, 22, TFT_BLACK);
    tft.fillRect(10 + (((pos % 20) + 20) % 20) * passo, y + 2, 10, 18, TFT_YELLOW);
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.drawString("EC11: " + String(pos) + "    ", 10, y + 26, 2);
  }
  const bool b = digitalRead(PINO_EC11_BOTAO) == LOW;
  if (b && !btnAnt) { digitalWrite(PINO_BUZZER, HIGH); delay(60); digitalWrite(PINO_BUZZER, LOW); }
  btnAnt = b;
  delayMicroseconds(300);
}
