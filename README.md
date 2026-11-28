# Sir Inga: projeto da placa (PlatformIO)

Placa da bomba de seringa: ESP32-WROOM-32, driver DRV8825, tela de 2,8", encoder magnético AS5040, encoder
rotativo EC11, dois fins de curso e buzzer. Tudo aqui foi **testado na placa em 27/11/2026**.

O projeto tem o firmware completo de demonstração e **um exemplo pequeno por funcionalidade**. Cada exemplo
tem o seu próprio environment no `platformio.ini`. A ideia é usar os exemplos como referência e copiar para
o seu código só o que precisar.

## Como usar este ZIP com o PlatformIO

1. **Extraia o ZIP** numa pasta sua. Use um caminho curto e sem acentos, por exemplo `C:\projetos\sir_inga_placa`
   ou `~/projetos/sir_inga_placa`.
2. **Abra no VS Code** com a extensão **PlatformIO IDE** instalada: *File → Open Folder* e escolha a pasta
   `sir_inga_placa`, a que tem o `platformio.ini`.
3. **Espere o PlatformIO terminar de preparar o projeto.** Na primeira vez ele baixa sozinho a plataforma ESP32 e
   as bibliotecas nas versões certas, o que leva alguns minutos. Não instale nada à mão.
4. **Escolha o environment** na barra azul de baixo, no seletor `env:...`, ou na aba do PlatformIO em
   *Project Tasks → nome do env*.
   - `demo` é o firmware completo.
   - `ex_*` são os exemplos (veja a tabela abaixo).
5. **Grave:** coloque a placa em modo de gravação (BOOT + EN, ver "Como gravar") e clique em **Upload** (a seta →).
   Depois aperte EN.
6. **Veja a serial:** clique em **Serial Monitor** (o ícone da tomada). A velocidade de 115200 já está configurada.

**Porta serial:** se o upload não achar a placa, ou se você tiver mais de uma porta, descomente `upload_port` e
`monitor_port` na seção `[sir_inga]` do `platformio.ini`. No Windows a porta é `COM3`, `COM5` etc. (veja no
Gerenciador de Dispositivos). No Linux é `/dev/ttyUSB0`. O adaptador CP2102 pode precisar do driver da Silicon Labs
no Windows.

**Pelo terminal**, o mesmo fluxo:

## Começo rápido

```bash
pio run -e ex_motor -t upload     # grava um exemplo (veja a tabela abaixo)
pio device monitor                # serial a 115200
pio run -e demo -t upload         # firmware completo
```

**Como gravar:** a placa não tem auto-reset. Segure **BOOT (SW2)**, aperte e solte **EN (SW1)**, solte BOOT e
rode o upload. Depois, aperte EN. Do adaptador USB-serial, ligue só **TX → J_UART 3, RX → J_UART 2 e
GND → J_UART 4**. Não ligue o 3V3.

## Environments

| Env | Arquivo | O que faz |
|---|---|---|
| `demo` | `src/` (menos `exemplos/`) | Firmware completo: tela com 3 páginas (ângulo, posição, Sir Inga), vai-e-vem entre os fins de curso, pausa, alarmes |
| `ex_leds` | `src/exemplos/ex_leds.cpp` | LED1 e LED2 piscando alternados |
| `ex_motor` | `src/exemplos/ex_motor.cpp` | 1 volta para cada lado com STEP/DIR "na mão", lendo o nFAULT |
| `ex_fim_curso` | `src/exemplos/ex_fim_curso.cpp` | Leitura dos 2 fins de curso com debounce |
| `ex_curso` | `src/exemplos/ex_curso.cpp` | Homing: sobe até a chave de cima, desce até a de baixo e mede o curso |
| `ex_ec11_buzzer` | `src/exemplos/ex_ec11_buzzer.cpp` | EC11 (giro e botão, clique curto e longo) e buzzer |
| `ex_as5040` | `src/exemplos/ex_as5040.cpp` | AS5040 por interrupção, com Index. O botão do EC11 compara 1 volta do motor com 1024 contagens |
| `ex_tela` | `src/exemplos/ex_tela.cpp` + imagem | Tela com TFT_eSPI: diagnóstico, RGB, imagem do Sir Inga, EC11 |
| `native` | `test/` | Testes das contas em `lib/calculos`, rodando no PC (`pio test -e native`) |

Todos usam `include/pinos.h` e `include/config_mecanica.h`. Se mudar um pino ou uma constante, a mudança vale
para todos.

## Como levar para o seu projeto

1. **`platformio.ini`:** copie a seção `[sir_inga]` inteira (plataforma, `lib_deps`, `build_flags`) e faça o seu
   env com `extends = sir_inga`. Se preferir, cole o conteúdo direto no seu `[env:...]`.
   - **Mantenha as versões fixas** (`espressif32@6.5.0`, `TFT_eSPI@2.5.43`, `FastAccelStepper@0.33.9`). Foram as
     validadas.
   - **Não instale o TFT_eSPI global e não edite o `User_Setup.h`.** A tela é configurada só pelos `build_flags`.
     Se outro `User_Setup` entrar, a tela sai de lado, com chuvisco ou com as cores trocadas.
2. **`include/pinos.h` e `include/config_mecanica.h`:** copie os dois. São a referência dos pinos e das
   constantes medidas.
3. **Funcionalidades:** escolha um dos caminhos:
   - **Módulos do firmware completo** (`encoder_motor`, `quadratura`, `ui_input`, `buzzer`, `display`,
     `movimento`, `lib/calculos`). São mais robustos: PCNT, FastAccelStepper, tarefas e alarmes.
   - **Trechos dos exemplos**, que são mais simples e não dependem de mais nada.

   **Não misture** a leitura do AS5040 por interrupção (exemplo) com a por PCNT (módulo) no mesmo pino.
4. **PCNT:** o FastAccelStepper usa a unidade **0**. Os módulos usam a **6** (AS5040) e a **7** (EC11). Se você
   usar o PCNT para outra coisa, escolha entre a 1 e a 5.

## Hardware validado (27/11/2026)

| Item | Valor / regra |
|---|---|
| Alimentação | **12 V obrigatório.** Com 5 V, o DRV8825 fica abaixo do VM mínimo (8,2 V), o nFAULT vai a baixo e o ESP32 reseta (brownout) |
| Motor | NEMA 17, 200 passos/volta, **1/16 = jumper só no MODE2** (R66 pad 1 = 3,3 V, R5 pad 1 = 0 V) |
| Fuso | **1 mm/volta → 3200 micropassos/mm** |
| Sentido | **DIR alto = desce** (empurra a seringa), por isso `DIR_INVERTIDO = true` |
| Curso | **41 voltas = 41 mm** entre as chaves |
| Corrente | **VREF 0,37 V** (~0,74 A/fase), ajustado no R38 e medido no C7. Com 0,54 V o driver esquentou e deu nFAULT (desligamento térmico) em movimento contínuo |
| Fins de curso | **J_END1 (GPIO39) = embaixo, J_END2 (GPIO34) = em cima.** Baixo = acionado. Ligar **comum + NA**. A chave precisa de 0,7 a 1,4 volta de recuo para soltar |
| AS5040 | 1024 contagens/volta, 1 Index/volta. **O CSn do módulo tem que ir ao GND.** Ímã centrado, a 0,5–1,5 mm do chip. **Subir = contagem diminui** |
| EC11 | 4 contagens por clique, 0 erros. Botão no GPIO36, baixo = apertado |
| Tela | Módulo 2,8" "240x320 V1.1" **nativo em paisagem**: `ILI9342_DRIVER` + `TFT_RGB_ORDER=1`. `TELA_ROTACAO = 1` deixa em pé |
| Buzzer | Ativo, GPIO32 alto = toca, sem PWM |

## Armadilhas

- **GPIO2** (LED2) precisa estar baixo para gravar. Só configure como saída no `setup()`.
- **GPIO14** (AS5040 A): o ESP32 gera um sinal nele no boot. **Nunca** configure como saída.
- **GPIO15** (AS5040 B): se estiver alto no boot, aparece o log da ROM na serial. É normal.
- **GPIO34/35/36/39** são só entrada e não têm pull interno. Os pull-ups estão na placa.
- **GPIO36 e GPIO39** dão um pulso falso quando o ADC ou o Wi-Fi ligam (errata 3.11 do ESP32). Use leitura
  periódica com debounce, e não só interrupção por borda.
- **Ruído na USB:** passe os fios do CP2102 **longe** dos fios do motor e com o GND firme. Num teste, o
  ruído derrubou o controlador USB do PC, que só voltou depois de reiniciar.
- **Ligue e desligue o motor só com a fonte desligada.**
- Se a gravação falhar com `No serial data received`: refaça o BOOT + EN e firme os fios do J_UART.

## Estrutura

```
platformio.ini         [sir_inga] comum + env:demo + env:ex_* + env:native
include/               pinos.h, config_mecanica.h, config_demo.h, imagem_sir_inga.h
src/main.cpp           demo: loop, serial (h = ajuda), LEDs
src/movimento.*        demo: vai-e-vem, fins de curso, pausa, alarmes (FastAccelStepper)
src/encoder_motor.*    AS5040 por PCNT (unidade 6) + Index
src/ui_input.*         EC11 por PCNT (unidade 7) + botão
src/quadratura.*       leitura x4 do PCNT
src/display.*          telas do demo (TFT_eSPI)
src/buzzer.*           bipes sem bloquear
src/imagem_sir_inga.cpp  imagem 240x240 RGB565 (gerada por tools/converter_imagem.py)
src/exemplos/          um exemplo por funcionalidade (env:ex_*)
lib/calculos/          contas puras (testadas no env:native)
SCH_Sir Inga_2026-11-16.pdf  esquemático
```

## Firmware completo (env:demo)

| Ação | O que acontece |
|---|---|
| Ligar | Diagnóstico da tela (RGB), tela do Sir Inga, motor desabilitado |
| 1º clique no EC11 | Desce até o fim de curso inferior, sobe até o superior e repete, com um bipe a cada batida |
| Girar o EC11 | Troca de tela: **Ângulo** (AS5040, zero no Index) → **Posição** (%) → **Sir Inga** |
| Clique | Pausa. Outro clique continua |
| Alarme | Quadro vermelho e bipe. Um clique reconhece, outro recomeça |

Serial a 115200: `h` ajuda, `p` = botão, `t` = próxima tela, `s` = status, `d` = diagnóstico da tela, `b` = bipe.
