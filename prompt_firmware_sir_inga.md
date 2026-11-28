# Prompt para o firmware da placa Sir Inga (bomba de infusão de seringa)

> Fonte de verdade do hardware: a netlist do PCB roteado e enviado para fabricação, exportada do EasyEDA Pro
> em 04/11/2026 e conferida de novo em 14/11/2026 sem nenhuma diferença (`netlist_pcb_2026-11-14.enet`, 91 componentes, 74 redes), e o BOM do projeto.
> Os itens marcados **[VERIFICAR]** dependem da mecânica ou de decisões do grupo. Não invente esses valores:
> deixe-os como constantes de configuração e pergunte.

## Seu papel

Você vai escrever o firmware da **Sir Inga**, uma bomba de infusão de seringa feita como projeto integrador.
Um **ESP32** controla:
- um **motor de passo** pelo driver **DRV8825**, que empurra o êmbolo da seringa por um fuso;
- um **encoder magnético AS5040** no eixo do motor, para conferir se o motor andou de verdade;
- uma **tela TFT SPI de 2,8" (ILI9341)**;
- um **encoder rotativo EC11** com botão, que é a interface do usuário;
- **2 fins de curso**, um **buzzer** e **2 LEDs** de status.

Use este documento como a descrição completa do hardware. Se precisar de algo que não está aqui, pergunte.

## Ambiente

- **PlatformIO + framework Arduino (ESP32)**, `board = esp32dev`.
- **MCU: ESP32-WROOM-32-N4** (U7):
  - 4 MB de flash e **sem PSRAM**, então um framebuffer cheio de 240×320×16 bit (150 kB) não cabe com folga. Use
    sprites parciais ou desenho direto.
  - **A placa não tem USB.** A gravação e o log são por um adaptador USB-serial externo no **J_UART**.
- **Gravação manual, porque não há auto-reset:** segure **BOOT (SW2)**, aperte e solte **EN (SW1)**, solte BOOT e
  rode o upload. Depois da gravação, aperte EN.
- Bibliotecas sugeridas (proponha outras se tiver motivo):
  - **TFT_eSPI** ou **LovyanGFX** para a tela;
  - **FastAccelStepper** para gerar o STEP por hardware, com rampa;
  - **ESP32Encoder** (PCNT) para o AS5040 e o EC11.

## Alimentação (não é controlada pelo firmware)

| Rede | Origem | Alimenta |
|---|---|---|
| **+12V** | J_PWR (jack DC) → D1 Schottky RB050LA-30 (proteção contra inversão) | VMOT do DRV8825, entrada do buck |
| **5V12** (≈ 5,13 V) | Buck **MP1482** (U2; FB 100k/22k) | tela (VCC e backlight), buzzer, AS5040, entrada do LDO |
| **+3V3** | **AMS1117-3.3** (U3) | ESP32, pull-ups, jumpers de microstep |

- Há 3 LEDs de presença de tensão (12V, 5V12 e 3V3), sem ligação com o firmware.
- **J_UART pino 1 é o +3V3 da placa.** Com a placa ligada nos 12 V, **não ligue o 3V3 do adaptador USB-serial**.
  Use só TX, RX e GND.

## Mapa de pinos do ESP32 (pino = pino do módulo WROOM)

"Na placa" é o condicionamento que já existe no hardware. Onde há pull externo, o firmware não precisa ativar
o interno.

### Motor (DRV8825, U4)

| GPIO | Pino | Rede | Liga em | Dir. | Na placa | Lógica |
|---|---|---|---|---|---|---|
| **25** | 10 | STEP_GPIO25 | U4.22 STEP, via R36 100 Ω | saída | — | um micropasso a cada borda de subida |
| **26** | 11 | DIR_GPIO26 | U4.20 DIR, via R37 100 Ω | saída | — | sentido **[VERIFICAR]**: qual nível empurra o êmbolo |
| **27** | 12 | NENBL_GPIO27 | U4.21 nENBL | saída | pull-up 10 kΩ (R64) | **baixo = motor habilitado**. Desabilitado do boot até o firmware |
| **33** | 9 | NFAULT_GPIO33 | U4.18 nFAULT (dreno aberto) | entrada | pull-up 10 kΩ (R65) | **baixo = falha** (sobrecorrente ou temperatura) |

### Tela TFT 2,8" (U1, módulo MSP2807, ILI9341 240×320) no VSPI

| GPIO | Pino | Rede | Pino da tela | Na placa |
|---|---|---|---|---|
| **18** | 30 | SCK_GPIO18 | 7 SCK | 33 Ω em série (R63) |
| **23** | 37 | MOSI_GPIO23 | 6 SDI | 33 Ω (R61) |
| **19** | 31 | MISO_GPIO19 | 9 SDO | direto |
| **5** | 29 | CS_GPIO5 | 3 CS | 33 Ω (R34) |
| **17** | 28 | DC/RS_GPIO17 | 5 DC | 33 Ω (R62) |
| **16** | 27 | RST_GPIO16 | 4 RESET | 33 Ω (R30) + pull-up 10 kΩ (R31) |

- Tela pinos 1 (VCC) e 8 (LED) estão no **5V12**: **o backlight fica sempre aceso**, sem controle de brilho.
- **Touch (pinos 10–14) e cartão SD (15–18) não estão ligados.**
- O MSP2807 tem regulador próprio de 3,3 V, por isso o VCC em 5 V é normal.

### Interface: encoder EC11 (SW3)

| GPIO | Pino | Rede | Liga em | Na placa | Lógica |
|---|---|---|---|---|---|
| **22** | 36 | GPIO22 | EC11 A, via R50 1 kΩ | pull-up 10 kΩ (R39) + 10 nF (C32) | quadratura |
| **21** | 33 | GPIO21 | EC11 B, via R58 1 kΩ | pull-up 10 kΩ (R57) + 10 nF (C34) | quadratura |
| **36** (VP) | 4 | GPIO36/VP | EC11 botão (D), via R60 1 kΩ | pull-up 10 kΩ (R59) + 100 nF (C35), τ ≈ 1 ms | **baixo = pressionado**. Só entrada |

O comum do encoder (C) e o outro lado do botão (E) vão ao GND. O RC já tira a maior parte do bounce. Use o PCNT ou
interrupção com tabela de estados, mais um debounce de software leve no botão (clique curto, clique longo).

### Encoder do motor: AS5040 (externo, no J_ENC)

| GPIO | Pino | Rede | J_ENC | Na placa |
|---|---|---|---|---|
| **14** | 13 | A_EXT_GPIO14 | 2 = A | divisor **4,7 kΩ série (R4) / 10 kΩ ao GND (R15)** |
| **15** | 23 | B_EXT_GPIO15 | 3 = B | divisor R13 4,7 kΩ / R17 10 kΩ |
| **13** | 16 | INDEX_GPIO13 | 4 = Index | divisor R14 4,7 kΩ / R16 10 kΩ |

- O J_ENC tem 5 vias: **1 = 5V12**, 2 = A, 3 = B, 4 = Index, 5 = GND. O AS5040 roda em 5 V e os divisores reduzem
  as saídas de 5 V para ≈ 3,4 V.
- **Com o encoder desligado, as três entradas ficam em 0** por causa do 10 kΩ ao GND. Use isso para detectar o encoder
  ausente: o Index nunca pulsa e A/B não mudam com o motor girando.
- Leia só por **quadratura no PCNT** (x4), com o filtro de glitch ligado. A interface serial do AS5040 não está ligada.
- Configuração de fábrica do AS5040: modo quadratura com 256 pulsos por volta por canal, ou seja **1024 contagens por
  volta em x4**, e Index de 1 LSB por volta. **[VERIFICAR]** se o módulo usado está nesse modo.

### Fins de curso

| GPIO | Pino | Rede | Conector | Na placa | Lógica |
|---|---|---|---|---|---|
| **39** (VN) | 5 | ENDSTOP_GPIO39/VN | J_END1 pino 1 (pino 2 = GND) | pull-up 4,7 kΩ (R20) + 1 kΩ série (R67) + 100 nF (C37) | **baixo = acionado** (chave NA para GND). Só entrada |
| **34** | 6 | ENDSTOP_GPIO34 | J_END2 pino 1 | R69 4,7 kΩ + R70 1 kΩ + C38 100 nF | idem |

**[VERIFICAR]** qual fim de curso fica em cada ponta: seringa vazia (êmbolo no fim) e início do curso ou retração.
Também é preciso confirmar se as chaves são NA (normalmente abertas).

### Buzzer, LEDs e UART

| GPIO | Pino | Rede | Liga em | Lógica |
|---|---|---|---|---|
| **32** | 8 | BUZZER_GPIO32 | base do Q1 BC817 via 1 kΩ (R33), pull-down 10 kΩ (R44) | **alto = toca**. Buzzer **ativo** TMB12A05 (~2,4 kHz) em 5V12, com diodo de roda-livre D2: basta ligar e desligar, sem PWM |
| **4** | 26 | LED_GPIO4 | LED1 → 100 Ω (R10) → GND | alto = aceso |
| **2** | 24 | LED_GPIO2 | LED2 → 100 Ω (R11) → GND | alto = aceso |
| **1** (TXD0) | 35 | TX_ESP | J_UART pino 2 | UART0, log a 115200 |
| **3** (RXD0) | 34 | RX_ESP | J_UART pino 3 | UART0 |
| **0** | 25 | — | SW2 (BOOT) ao GND, pull-up 10 kΩ | pode ser lido como um botão extra depois do boot |
| EN | 3 | — | SW1 (RESET) ao GND, 10 kΩ + 1 µF | reset |

J_UART: **1 = +3V3 · 2 = TX do ESP · 3 = RX do ESP · 4 = GND**.

### Pinos livres e cuidados de boot

- **Sobram só o GPIO35** (somente entrada, sem pull) **e o GPIO12**. Evite o GPIO12: ele é strapping da tensão da
  flash, e se estiver alto no boot o módulo não inicia. Os GPIO6–11 são da flash.
- **GPIO2:** precisa estar baixo no boot para gravar. O LED com resistor ao GND garante isso, e o pino só vira saída
  depois.
- **GPIO15:** com o pull-down de 10 kΩ, ele fica baixo no boot e **a ROM não imprime o log de boot**. É normal; o log
  do firmware funciona.
- **GPIO14:** o ESP32 gera um sinal nele durante o boot. Nunca configure como saída.
- **GPIO34/35/36/39:** são só entrada e não têm pull interno. Os pulls externos já estão na placa.

## DRV8825: detalhes que o firmware precisa saber

- **nRESET e nSLEEP estão fixos em alto** (ligados ao V3P3OUT do driver). O driver fica sempre acordado e o único
  controle de liga e desliga é o **nENBL** (GPIO27).
- **DECAY sem ligação:** modo misto (*mixed decay*).
- **Microstep por jumper no H2**, não por firmware. Cada MODE tem pull-down de 100 kΩ, e o jumper liga ao 3V3:

  | Par do H2 | Sinal |
  |---|---|
  | 1–2 | MODE0 |
  | 3–4 | MODE1 |
  | 5–6 | MODE2 |

  **[VERIFICAR]** na serigrafia: no layout, as posições de MODE0 e MODE2 foram trocadas em relação ao esquemático.

  | MODE2 MODE1 MODE0 | Passo |
  |---|---|
  | 0 0 0 (sem jumper) | completo |
  | 0 0 1 | 1/2 |
  | 0 1 0 | 1/4 |
  | 0 1 1 | 1/8 |
  | 1 0 0 | 1/16 |
  | 1 0 1 / 1 1 x | 1/32 |

  O firmware não consegue ler os jumpers. Deixe o microstep como uma constante de configuração, `MICROSTEP`.
  **[VERIFICAR]** o valor que será usado, sugerido 1/16 ou 1/32 para um fluxo suave.
- **Tempos mínimos:**
  - STEP alto ≥ 1,9 µs e baixo ≥ 1,9 µs, ou seja, no máximo 250 kHz;
  - DIR estável ≥ 650 ns antes da borda do STEP;
  - depois de habilitar (nENBL baixo), espere ~1 ms antes de passar.
- **Corrente:** ajustada pelo trimpot R38. VREF vai de 0 a ≈ 1,03 V, pelo divisor de 22 kΩ ligado ao V3P3OUT, e a
  corrente é **I = VREF / (5 × 0,1 Ω)**, de 0 a ≈ 2 A. É ajuste de bancada.
- **Saída do motor (U9, XH 4 vias):** bobina A nos pinos **1 (AOUT1) e 2 (AOUT2)**; bobina B nos pinos **4 (BOUT1)
  e 3 (BOUT2)**.
- **nFAULT:** interrupção na borda de descida → desabilitar o motor (nENBL alto) → alarme.

## Constantes mecânicas [VERIFICAR, não invente]

Agrupe tudo em um arquivo de configuração (por exemplo `include/config_mecanica.h`):
- **passos por volta do motor**, normalmente 200 (1,8°);
- **`MICROSTEP`**, que vem do jumper H2;
- **passo do fuso** em mm por volta, e a redução, se houver;
- **diâmetro interno da seringa** para cada modelo suportado (5, 10, 20 e 60 mL…), que dá o volume por mm;
- **sentido do DIR** que empurra o êmbolo;
- **contagens do AS5040 por volta** (1024, em x4).

A conversão central é:
`volume (mL) = deslocamento (mm) × área do êmbolo (mm²) / 1000` e
`micropassos/s = vazão (mL/h) / 3600 × 1000 / área × (passos × MICROSTEP / passo do fuso)`.
Cubra essa conversão com testes de unidade.

## Funções esperadas [o grupo deve confirmar o escopo]

1. **Configuração pela tela e pelo EC11:** escolher a seringa, a vazão (mL/h), o volume a infundir (mL) ou o tempo, e
   confirmar com clique. Clique longo para voltar ou cancelar.
2. **Infusão:** STEP com frequência constante e rampa curta na partida, mostrando na tela o volume infundido e o
   restante, a vazão e o tempo restante.
3. **Pausar, retomar e parar.** Purga/bolus opcional com o botão segurado.
4. **Retração e troca de seringa:** recuar até o fim de curso de início.
5. **Fim de infusão:** alarme sonoro e LED. O motor para quando o volume alvo é atingido ou quando o fim de curso de
   "seringa vazia" aciona.

## Segurança (obrigatório)

- **O motor nasce desabilitado.** O nENBL só vai a baixo depois que a configuração for confirmada pelo usuário.
- **Qualquer fim de curso acionado no sentido do movimento** → parar e desabilitar na hora, dentro da interrupção.
- **nFAULT baixo** → parar, desabilitar e mostrar um alarme.
- **Oclusão ou travamento:** compare os passos comandados com as contagens do AS5040. Se a diferença passar de um
  limite **[VERIFICAR]**, por exemplo 5 % ou N contagens numa janela, é êmbolo travado, oclusão ou perda de passo:
  parar e alarmar.
- **Encoder ausente** (sem nenhuma contagem com o motor girando): alarme. Não infundir "às cegas".
- **Watchdog** (task WDT) ativo. Num reset inesperado, voltar com o motor desabilitado e avisar na tela.
- O buzzer e o LED piscando indicam o alarme até o usuário reconhecer com um clique.

## Estrutura sugerida

- Módulos separados:
  - `motor` (DRV8825 + FastAccelStepper);
  - `encoder_motor` (PCNT do AS5040);
  - `ui_input` (EC11);
  - `display` (telas);
  - `infusao` (máquina de estados: CONFIG → PRONTO → INFUNDINDO ↔ PAUSADO → FIM/ALARME);
  - `seguranca`;
  - `config_mecanica.h`.
- Toda a matemática de vazão, volume e passos fica em funções puras, testáveis no `env:native` com Unity.
- Um **modo de bancada** pelo serial (`h` ajuda), para testar cada periférico isolado:
  - girar N passos;
  - ler o PCNT;
  - ler os fins de curso;
  - bipar;
  - mostrar uma tela de teste.

## Entregáveis

1. Projeto PlatformIO compilando para `esp32dev`, com testes nativos das conversões.
2. Modo de bancada pelo serial, para validar a placa assim que ela chegar.
3. Lista das constantes [VERIFICAR] que ficaram com valor provisório.
