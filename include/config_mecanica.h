// Constantes mecanicas. [OK 27/11] = medido na bancada em 27/11/2026.
#pragma once

// ---- Motor e DRV8825 ----
// [OK 27/11] passos por volta do motor (NEMA 17, 1,8 graus = 200).
constexpr int PASSOS_POR_VOLTA = 200;
// [OK 27/11] microstep escolhido pelos jumpers do H2 (o firmware nao le os jumpers).
// 1/16 = jumper so no MODE2. Confira: R66 pad 1 = 3,3 V e R5 pad 1 = 0 V.
// Lembre que MODE0 e MODE2 estao trocados na serigrafia em relacao ao esquematico.
constexpr int MICROSTEP = 16;
// [OK 27/11] true: DIR alto = desce (empurra a seringa). Fuso de 1 mm/volta -> 3200 micropassos/mm.
// Mesmo errado, o vai-e-vem funciona: o firmware percebe qual fim de curso
// bateu e corrige o sentido sozinho (e avisa no serial).
constexpr bool DIR_INVERTIDO = true;   // medido 27/11: DIR alto = desce

// ---- Fins de curso ----
// [OK 27/11] conector na ponta de BAIXO da guia: 1 = J_END1 (GPIO39), 2 = J_END2 (GPIO34).
// Define o 0 % do grafico. O outro conector e o 100 %.
constexpr int FIM_INFERIOR_CONECTOR = 1;

// ---- Encoder magnetico AS5040 ----
// [OK 27/11] quadratura 256 pulsos/volta = 1024 contagens em x4 (CSn do modulo no GND!).
// Motor subindo -> contagem diminui.
constexpr int AS5040_CONTAGENS_POR_VOLTA = 1024;
// true inverte o sentido de giro do angulo mostrado.
constexpr bool AS5040_INVERTIDO = false;

// ---- Encoder rotativo EC11 ----
// [OK 27/11] contagens x4 por "clique" do EC11.
constexpr int EC11_CONTAGENS_POR_DETENTE = 4;
// true inverte o sentido da troca de tela.
constexpr bool EC11_INVERTIDO = false;

// ---- Tela ----
// Rotacao da TFT_eSPI que deixa a tela EM PE (240 x 320) na montagem final.
// Com o ILI9342_DRIVER so 1 e 3 ficam em pe; se aparecer de cabeca para baixo, troque para 3.
constexpr int TELA_ROTACAO = 1;
