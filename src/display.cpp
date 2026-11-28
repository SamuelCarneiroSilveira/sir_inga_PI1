#include "display.h"

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <math.h>
#include <string.h>

#include "calculos.h"
#include "config_mecanica.h"
#include "imagem_sir_inga.h"

namespace {

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// Paleta tirada da imagem: mar ao entardecer e o caranguejo laranja.
constexpr uint16_t COR_FUNDO = rgb(10, 20, 40);
constexpr uint16_t COR_PAINEL = rgb(24, 40, 68);
constexpr uint16_t COR_LARANJA = rgb(255, 122, 26);
constexpr uint16_t COR_AREIA = rgb(250, 236, 210);
constexpr uint16_t COR_TINTA = rgb(40, 20, 8);
constexpr uint16_t COR_MAR = rgb(0, 170, 255);
constexpr uint16_t COR_MAR_CLARO = rgb(120, 225, 255);
constexpr uint16_t COR_MAR_ESCURO = rgb(0, 85, 165);
constexpr uint16_t COR_VERDE = rgb(70, 205, 100);
constexpr uint16_t COR_AMARELO = rgb(255, 205, 40);
constexpr uint16_t COR_VERMELHO = rgb(215, 45, 45);
constexpr uint16_t COR_CINZA = rgb(125, 138, 160);
constexpr uint16_t COR_BRANCO = 0xFFFF;

constexpr int LARG = 240;
constexpr int CAB_ALT = 40;
constexpr int ROD_Y = 292;
constexpr int ROD_ALT = 28;

const char* const TITULO[NUM_TELAS] = {"ANGULO", "POSICAO", "SIR INGA"};

// ---- Tela 0: angulo ----
constexpr int DIAL_TAM = 168;
constexpr int DIAL_X = (LARG - DIAL_TAM) / 2;
constexpr int DIAL_Y = 46;
constexpr int NUM_Y = 220;   // numero grande (fonte 7, 48 px)
constexpr int INFO_Y = 274;  // linha de baixo (fonte 2, 16 px)

// ---- Tela 1: posicao ----
constexpr int BAR_X = 52;
constexpr int BAR_W = 56;
constexpr int BAR_Y0 = 60;   // 100 %
constexpr int BAR_Y1 = 276;  // 0 %
constexpr int BAR_H = BAR_Y1 - BAR_Y0;
constexpr int PONT_X = BAR_X + BAR_W + 5;
constexpr int COL_X = 182;   // centro da coluna da direita

// ---- Tela 2: imagem ----
constexpr int IMG_Y = 46;

TFT_eSPI tft;
TFT_eSprite s_dial(&tft);
bool s_dialOk = false;

int s_tela = 2;  // liga mostrando o mascote
bool s_forcar = true;
bool s_alarmeDesenhado = false;

// Cache do que esta na tela, para redesenhar so o que mudou.
int s_chipChave = -1;
const char* s_rodTexto = nullptr;
int s_rodTela = -1;
float s_ultRadDial = -10.0f;
char s_ultNum[12] = "";
char s_ultInfo[48] = "";
uint16_t s_ultInfoCor = 0;
int s_numX = 0;
int s_numLarg = 0;
int s_barH = -1;
int s_pontY = -1;
int s_pctInt = -2;
int s_icone = -1;
char s_ultRotulo[20] = "";
char s_ultBatidas[24] = "";
char s_ultCurso[32] = "";

// ------------------------------------------------------------ utilitarios

// Escreve um texto so se mudou; a "padding" apaga o texto anterior sem piscar.
void textoSeMudou(char* cache, size_t tam, const char* texto, int x, int y, uint8_t datum, int fonte,
                  uint16_t cor, int padding) {
  if (strcmp(cache, texto) == 0) return;
  tft.setTextDatum(datum);
  tft.setTextColor(cor, COR_FUNDO);
  tft.setTextPadding(padding);
  tft.drawString(texto, x, y, fonte);
  tft.setTextPadding(0);
  strncpy(cache, texto, tam - 1);
  cache[tam - 1] = '\0';
}

void desenharCabecalho() {
  tft.fillRect(0, 0, LARG, CAB_ALT, COR_LARANJA);
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(COR_TINTA, COR_LARANJA);
  tft.drawString(TITULO[s_tela], 10, CAB_ALT / 2 + 1, 4);
}

void desenharChip(const StatusMov& st) {
  const int chave = (int)st.estado * 4 + (st.subindo ? 2 : 0) + (st.alarmeReconhecido ? 1 : 0);
  if (chave == s_chipChave) return;
  s_chipChave = chave;

  const char* txt = "PRONTO";
  uint16_t fundo = COR_CINZA;
  uint16_t tinta = COR_TINTA;
  int seta = 0;  // 1 = cima, -1 = baixo
  switch (st.estado) {
    case EstadoMov::AGUARDANDO: break;
    case EstadoMov::MOVENDO:
    case EstadoMov::NO_FIM:
      txt = st.subindo ? "SUBINDO" : "DESCENDO";
      fundo = st.subindo ? COR_VERDE : COR_MAR;
      seta = st.subindo ? 1 : -1;
      break;
    case EstadoMov::PAUSADO:
      txt = st.alarmeReconhecido ? "PARADO" : "PAUSADO";
      fundo = COR_AMARELO;
      break;
    case EstadoMov::ALARME:
      txt = "ALARME";
      fundo = COR_VERMELHO;
      tinta = COR_BRANCO;
      break;
  }

  constexpr int CX = 128, CY = 8, CW = 104, CH = 24;
  tft.fillRect(CX - 2, CY - 2, CW + 4, CH + 4, COR_LARANJA);
  tft.fillSmoothRoundRect(CX, CY, CW, CH, CH / 2, fundo, COR_LARANJA);
  int textoX = CX + CW / 2;
  if (seta != 0) {
    const int ax = CX + 16, ay = CY + CH / 2;
    if (seta > 0) tft.fillTriangle(ax - 6, ay + 4, ax + 6, ay + 4, ax, ay - 6, tinta);
    else tft.fillTriangle(ax - 6, ay - 4, ax + 6, ay - 4, ax, ay + 6, tinta);
    textoX += 9;
  }
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(tinta, fundo);
  tft.drawString(txt, textoX, CY + CH / 2 + 1, 2);
}

void desenharRodape(const char* texto, uint16_t cor) {
  if (texto == s_rodTexto && s_rodTela == s_tela) return;
  s_rodTexto = texto;
  s_rodTela = s_tela;
  tft.fillRect(0, ROD_Y, LARG, ROD_ALT, COR_FUNDO);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(cor, COR_FUNDO);
  tft.drawString(texto, LARG / 2, ROD_Y + 1, 2);
  for (int i = 0; i < NUM_TELAS; ++i) {
    const int x = LARG / 2 + (i - 1) * 16;
    if (i == s_tela) tft.fillCircle(x, ROD_Y + 22, 3, COR_LARANJA);
    else tft.drawCircle(x, ROD_Y + 22, 3, COR_CINZA);
  }
}

const char* textoRodape(const StatusMov& st, const char* aviso, uint16_t* cor) {
  *cor = COR_CINZA;
  switch (st.estado) {
    case EstadoMov::AGUARDANDO:
      if (aviso != nullptr) {
        *cor = COR_AMARELO;
        return aviso;
      }
      *cor = COR_AREIA;
      return "aperte o botao para iniciar";
    case EstadoMov::ALARME:
      *cor = COR_AREIA;
      return "aperte para reconhecer";
    case EstadoMov::PAUSADO:
      *cor = COR_AREIA;
      return st.alarmeReconhecido ? "aperte para recomecar" : "aperte para continuar";
    default:
      return "gire: tela  |  aperte: pausa";
  }
}

void desenharAlarme(const StatusMov& st) {
  constexpr int X = 14, Y = 92, W = LARG - 28, H = 130;
  tft.fillSmoothRoundRect(X, Y, W, H, 10, COR_VERMELHO, COR_FUNDO);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(COR_BRANCO, COR_VERMELHO);
  tft.drawString("ALARME", LARG / 2, Y + 16, 4);
  tft.drawString(movimento_textoAlarme(st.alarme), LARG / 2, Y + 58, 2);
  tft.setTextColor(COR_AREIA, COR_VERMELHO);
  tft.drawString("motor parado", LARG / 2, Y + 84, 2);
  tft.drawString("veja o log no serial", LARG / 2, Y + 102, 2);
}

// ------------------------------------------------------------ tela 0: angulo

void desenharDial(float rad) {
  constexpr int c = DIAL_TAM / 2;
  s_dial.fillSprite(COR_FUNDO);
  s_dial.fillCircle(c, c, c - 2, COR_PAINEL);
  s_dial.drawCircle(c, c, c - 2, COR_CINZA);

  // Arco de 0 ate o angulo, saindo do topo no sentido horario.
  // No drawArc do TFT_eSPI 0 grau fica embaixo (6 h) e cresce no sentido horario.
  const uint32_t graus = (uint32_t)lroundf(rad * 180.0f / calc::PI_F) % 360;
  if (graus > 0) {
    uint32_t fim = (180 + graus) % 360;
    if (fim == 0) fim = 360;
    s_dial.drawArc(c, c, c - 6, c - 13, 180, fim, COR_LARANJA, COR_PAINEL, false);
  }

  // Marcas a cada pi/8, maiores a cada pi/2.
  for (int i = 0; i < 16; ++i) {
    const float a = i * calc::DOIS_PI_F / 16.0f;
    const float s = sinf(a), co = cosf(a);
    const bool maior = (i % 4) == 0;
    const float r0 = maior ? c - 30 : c - 22, r1 = c - 16;
    s_dial.drawLine(c + r0 * s, c - r0 * co, c + r1 * s, c - r1 * co, maior ? COR_AREIA : COR_CINZA);
  }
  s_dial.setTextColor(COR_CINZA, COR_PAINEL);
  s_dial.setTextDatum(MC_DATUM);
  s_dial.drawString("0", c, c - 42, 2);
  s_dial.drawString("1.57", c + 34, c, 2);
  s_dial.drawString("3.14", c, c + 42, 2);
  s_dial.drawString("4.71", c - 34, c, 2);

  // Ponteiro
  const float s = sinf(rad), co = cosf(rad);
  const float pX = c + (c - 18) * s, pY = c - (c - 18) * co;
  const float bX = c - 12 * s, bY = c + 12 * co;
  s_dial.fillTriangle(pX, pY, bX + 4 * co, bY + 4 * s, bX - 4 * co, bY - 4 * s, COR_AREIA);
  s_dial.fillCircle(c, c, 8, COR_LARANJA);
  s_dial.fillCircle(c, c, 3, COR_PAINEL);
}

void estaticoAngulo() {
  s_numLarg = tft.textWidth("0.0000", 7);
  const int largRad = tft.textWidth("rad", 4);
  s_numX = (LARG - (s_numLarg + 6 + largRad)) / 2;
  tft.setTextDatum(BL_DATUM);
  tft.setTextColor(COR_LARANJA, COR_FUNDO);
  tft.drawString("rad", s_numX + s_numLarg + 6, NUM_Y + 46, 4);
  if (!s_dialOk) {
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(COR_CINZA, COR_FUNDO);
    tft.drawString("(sem memoria para o mostrador)", LARG / 2, DIAL_Y + DIAL_TAM / 2, 2);
  }
}

void atualizarAngulo(const StatusMov& st, const LeituraEncoder& enc) {
  const float rad = enc.rad;
  if (s_dialOk && fabsf(rad - s_ultRadDial) > 0.008f) {  // ~0,5 grau
    desenharDial(rad);
    s_dial.pushSprite(DIAL_X, DIAL_Y);
    s_ultRadDial = rad;
  }

  char num[12];
  snprintf(num, sizeof num, "%.4f", rad);
  textoSeMudou(s_ultNum, sizeof s_ultNum, num, s_numX + s_numLarg, NUM_Y, TR_DATUM, 7, COR_AREIA,
               s_numLarg);

  char info[48];
  uint16_t cor = COR_CINZA;
  if (st.encoderAusente) {
    snprintf(info, sizeof info, "ENCODER AUSENTE?");
    cor = COR_VERMELHO;
  } else {
    snprintf(info, sizeof info, "%.1f graus  |  %s", rad * 180.0f / calc::PI_F,
             enc.indexVisto ? "Index OK" : "sem Index");
  }
  if (cor != s_ultInfoCor) s_ultInfo[0] = '\0';
  s_ultInfoCor = cor;
  textoSeMudou(s_ultInfo, sizeof s_ultInfo, info, LARG / 2, INFO_Y, TC_DATUM, 2, cor, LARG - 8);
}

// ------------------------------------------------------------ tela 1: posicao

uint16_t corDaBarra(int y) {
  const int alfa = 255 * (BAR_Y1 - y) / BAR_H;  // 255 no topo
  return tft.alphaBlend((uint8_t)constrain(alfa, 0, 255), COR_MAR_CLARO, COR_MAR_ESCURO);
}

void estaticoPosicao() {
  tft.drawRoundRect(BAR_X - 3, BAR_Y0 - 3, BAR_W + 6, BAR_H + 6, 5, COR_CINZA);
  tft.fillRect(BAR_X, BAR_Y0, BAR_W, BAR_H, COR_PAINEL);
  tft.setTextDatum(MR_DATUM);
  tft.setTextColor(COR_CINZA, COR_FUNDO);
  for (int p = 0; p <= 100; p += 25) {
    const int y = BAR_Y1 - p * BAR_H / 100;
    char t[5];
    snprintf(t, sizeof t, "%d", p);
    tft.drawString(t, BAR_X - 10, y, 2);
    tft.drawFastHLine(BAR_X - 8, y, 4, COR_CINZA);
  }
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(COR_LARANJA, COR_FUNDO);
  tft.drawString("%", COL_X, 118, 4);
  tft.setTextColor(COR_CINZA, COR_FUNDO);
  tft.drawString("curso:", COL_X, 252, 2);
}

void desenharBarra(int h) {
  if (h == s_barH) return;
  if (s_barH < 0) {  // redesenho completo
    tft.fillRect(BAR_X, BAR_Y0, BAR_W, BAR_H - h, COR_PAINEL);
    if (h > 0) tft.fillRectVGradient(BAR_X, BAR_Y1 - h, BAR_W, h, corDaBarra(BAR_Y1 - h), corDaBarra(BAR_Y1));
  } else if (h > s_barH) {  // subiu: pinta so a faixa nova
    const int y = BAR_Y1 - h, alt = h - s_barH;
    tft.fillRectVGradient(BAR_X, y, BAR_W, alt, corDaBarra(y), corDaBarra(y + alt));
  } else {  // desceu: apaga so a faixa que sobrou
    tft.fillRect(BAR_X, BAR_Y1 - s_barH, BAR_W, s_barH - h, COR_PAINEL);
  }
  s_barH = h;
}

void desenharPonteiro(int y) {
  if (y == s_pontY) return;
  if (s_pontY >= 0) tft.fillRect(PONT_X, s_pontY - 8, 13, 17, COR_FUNDO);
  if (y >= 0) tft.fillTriangle(PONT_X, y, PONT_X + 11, y - 7, PONT_X + 11, y + 7, COR_LARANJA);
  s_pontY = y;
}

void desenharIcone(int icone) {
  if (icone == s_icone) return;
  s_icone = icone;
  constexpr int Y0 = 154, Y1 = 196;
  tft.fillRect(COL_X - 32, Y0 - 2, 64, Y1 - Y0 + 4, COR_FUNDO);
  switch (icone) {
    case 1: tft.fillTriangle(COL_X, Y0, COL_X - 24, Y1, COL_X + 24, Y1, COR_VERDE); break;
    case 2: tft.fillTriangle(COL_X, Y1, COL_X - 24, Y0, COL_X + 24, Y0, COR_MAR); break;
    case 3:
      tft.fillRect(COL_X - 17, Y0, 12, Y1 - Y0, COR_AMARELO);
      tft.fillRect(COL_X + 5, Y0, 12, Y1 - Y0, COR_AMARELO);
      break;
    case 4: tft.fillTriangle(COL_X - 15, Y0, COL_X - 15, Y1, COL_X + 21, (Y0 + Y1) / 2, COR_CINZA); break;
    default: break;
  }
}

void atualizarPosicao(const StatusMov& st) {
  // Barra e numero
  if (st.calibrado && st.pct >= 0.0f) {
    const int h = (int)lroundf(st.pct * BAR_H / 100.0f);
    desenharBarra(h);
    desenharPonteiro(BAR_Y1 - h);
    const int pct = (int)lroundf(st.pct);
    if (pct != s_pctInt) {
      s_pctInt = pct;
      char t[6];
      snprintf(t, sizeof t, "%d", pct);
      tft.setTextDatum(TC_DATUM);
      tft.setTextColor(COR_AREIA, COR_FUNDO);
      tft.setTextPadding(tft.textWidth("100", 7));
      tft.drawString(t, COL_X, 64, 7);
      tft.setTextPadding(0);
    }
  } else {
    desenharBarra(0);
    desenharPonteiro(-1);
    if (s_pctInt != -1) {
      s_pctInt = -1;
      tft.setTextDatum(TC_DATUM);
      tft.setTextColor(COR_CINZA, COR_FUNDO);
      tft.setTextPadding(tft.textWidth("100", 7));
      tft.drawString("--", COL_X, 64, 7);
      tft.setTextPadding(0);
    }
  }

  // Icone e rotulo do estado
  int icone = 4;
  const char* rotulo = "PRONTO";
  uint16_t cor = COR_CINZA;
  switch (st.estado) {
    case EstadoMov::MOVENDO:
    case EstadoMov::NO_FIM:
      icone = st.subindo ? 1 : 2;
      rotulo = st.subindo ? "SUBINDO" : "DESCENDO";
      cor = st.subindo ? COR_VERDE : COR_MAR;
      break;
    case EstadoMov::PAUSADO:
      icone = 3;
      rotulo = "PAUSADO";
      cor = COR_AMARELO;
      break;
    default: break;
  }
  desenharIcone(icone);
  // Coluna da direita: x de 128 a 236 (padding 108), sem encostar no ponteiro da barra.
  constexpr int PAD = 108;
  textoSeMudou(s_ultRotulo, sizeof s_ultRotulo, rotulo, COL_X, 206, TC_DATUM, 2, cor, PAD);

  char t[32];
  snprintf(t, sizeof t, "batidas: %lu", (unsigned long)st.batidas);
  textoSeMudou(s_ultBatidas, sizeof s_ultBatidas, t, COL_X, 232, TC_DATUM, 2, COR_CINZA, PAD);
  if (st.calibrado) {
    const float voltas = fabsf((float)(st.posSuperior - st.posInferior)) / (PASSOS_POR_VOLTA * MICROSTEP);
    snprintf(t, sizeof t, "%.1f voltas", voltas);
  } else {
    snprintf(t, sizeof t, "calibrando...");
  }
  textoSeMudou(s_ultCurso, sizeof s_ultCurso, t, COL_X, 270, TC_DATUM, 2, COR_CINZA, PAD);
}

// ------------------------------------------------------------ tela 2: imagem

void estaticoImagem() {
  const bool troca = tft.getSwapBytes();
  tft.setSwapBytes(true);
  tft.pushImage((LARG - IMG_SIR_INGA_LARGURA) / 2, IMG_Y, IMG_SIR_INGA_LARGURA, IMG_SIR_INGA_ALTURA,
                IMG_SIR_INGA);
  tft.setSwapBytes(troca);
}

// ------------------------------------------------------------ geral

void limparCaches() {
  s_chipChave = -1;
  s_rodTexto = nullptr;
  s_rodTela = -1;
  s_ultRadDial = -10.0f;
  s_ultNum[0] = s_ultInfo[0] = s_ultRotulo[0] = s_ultBatidas[0] = s_ultCurso[0] = '\0';
  s_barH = -1;
  s_pontY = -1;
  s_pctInt = -2;
  s_icone = -1;
}

void redesenharTudo() {
  tft.fillScreen(COR_FUNDO);
  limparCaches();
  desenharCabecalho();
  switch (s_tela) {
    case 0: estaticoAngulo(); break;
    case 1: estaticoPosicao(); break;
    default: estaticoImagem(); break;
  }
}

}  // namespace

void display_diagnostico() {
  setup_t s;
  tft.getSetup(s);
  Serial.printf("[tela] TFT_eSPI %s, driver 0x%04X, %dx%d, SPI escrita %.1f MHz, leitura %.1f MHz\n",
                s.version.c_str(), s.tft_driver, s.tft_width, s.tft_height, s.tft_spi_freq / 10.0f,
                s.tft_rd_freq / 10.0f);
  Serial.printf("[tela] pinos: MOSI=%d MISO=%d SCK=%d CS=%d DC=%d RST=%d\n", s.pin_tft_mosi,
                s.pin_tft_miso, s.pin_tft_clk, s.pin_tft_cs, s.pin_tft_dc, s.pin_tft_rst);

  // O modo (0x0A) e o teste de comunicacao: 0x9C = tela ligada, modo normal, sem sleep.
  // O ID (0xD3) usa um comando indexado (0xD9) que so o ILI9341 original aceita; o
  // controlador deste lote responde 00 00 00 e isso nao e defeito.
  const uint8_t modo = tft.readcommand8(0x0A, 1);
  uint8_t id[3];
  for (int i = 0; i < 3; ++i) id[i] = tft.readcommand8(0xD3, i + 1);

  Serial.printf("[tela] modo (0x0A): %02X -> ", modo);
  if (modo == 0x9C) {
    Serial.println("a tela responde. SPI, CS, DC, RESET e SDO funcionando.");
  } else if (modo == 0x00 || modo == 0xFF) {
    Serial.println("nenhuma resposta. Confira alimentacao do modulo, RESET, CS, SCK, MOSI e SDO.");
  } else {
    Serial.println("resposta inesperada (sinal ruim ou tela ainda em sleep).");
  }
  Serial.printf("[tela] ID (0xD3): %02X %02X %02X (00 93 41 = ILI9341 original; 00 00 00 = clone)\n",
                id[0], id[1], id[2]);

  // Teste visual: se a tela piscar vermelho, verde e azul, a escrita funciona.
  const uint16_t cores[3] = {TFT_RED, TFT_GREEN, TFT_BLUE};
  for (uint16_t c : cores) {
    tft.fillScreen(c);
    delay(300);
  }
  s_forcar = true;
}

void display_iniciar() {
  tft.init();
  tft.setRotation(TELA_ROTACAO);  // em pe, 240 x 320 (ver platformio.ini)
  if (tft.width() != LARG) {
    Serial.printf("[tela] AVISO: rotacao %d deu %dx%d; o layout espera 240x320\n", TELA_ROTACAO,
                  tft.width(), tft.height());
  }
  display_diagnostico();
  tft.fillScreen(COR_FUNDO);
  // Sprite de 16 bits para as cores baterem com o fundo (~56 kB de RAM).
  s_dial.setColorDepth(16);
  s_dialOk = s_dial.createSprite(DIAL_TAM, DIAL_TAM) != nullptr;
  if (!s_dialOk) Serial.println("[tela] sem memoria para o sprite do mostrador");
  s_forcar = true;
}

void display_mostrarTela(int indice) {
  if (indice < 0 || indice >= NUM_TELAS || indice == s_tela) return;
  s_tela = indice;
  s_forcar = true;
}

int display_telaAtual() { return s_tela; }

void display_atualizar(const StatusMov& mov, const LeituraEncoder& enc, const char* aviso) {
  const bool alarme = mov.estado == EstadoMov::ALARME;
  if (s_alarmeDesenhado && !alarme) s_forcar = true;  // saiu do alarme: tira o quadro vermelho

  if (s_forcar) {
    s_forcar = false;
    s_alarmeDesenhado = false;
    redesenharTudo();
  }

  desenharChip(mov);

  if (alarme) {
    if (!s_alarmeDesenhado) {
      desenharAlarme(mov);
      s_alarmeDesenhado = true;
    }
  } else {
    switch (s_tela) {
      case 0: atualizarAngulo(mov, enc); break;
      case 1: atualizarPosicao(mov); break;
      default: break;
    }
  }

  uint16_t cor;
  const char* rod = textoRodape(mov, aviso, &cor);
  desenharRodape(rod, cor);
}
