#!/usr/bin/env python3
"""Converte uma imagem (JPEG/PNG) em um vetor RGB565 para a tela ILI9341.

Uso:
    python3 tools/converter_imagem.py [imagem] [lado_px]

Padrao: a imagem do mascote na raiz do projeto, redimensionada para 240x240.
Gera src/imagem_sir_inga.cpp (dados, ficam na flash) e
include/imagem_sir_inga.h (declaracao). O firmware desenha com
tft.setSwapBytes(true) + tft.pushImage().
"""
import sys
from pathlib import Path

from PIL import Image

RAIZ = Path(__file__).resolve().parent.parent
ENTRADA_PADRAO = RAIZ / "b18ad322-7f9b-404d-ab26-e0be39619597.jpeg"
SAIDA_CPP = RAIZ / "src" / "imagem_sir_inga.cpp"
SAIDA_H = RAIZ / "include" / "imagem_sir_inga.h"


def rgb565(r: int, g: int, b: int) -> int:
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def main() -> None:
    entrada = Path(sys.argv[1]) if len(sys.argv) > 1 else ENTRADA_PADRAO
    lado = int(sys.argv[2]) if len(sys.argv) > 2 else 240

    img = Image.open(entrada).convert("RGB")
    # Recorte central quadrado antes de reduzir, caso a imagem nao seja quadrada
    w, h = img.size
    m = min(w, h)
    img = img.crop(((w - m) // 2, (h - m) // 2, (w + m) // 2, (h + m) // 2))
    img = img.resize((lado, lado), Image.LANCZOS)

    px = [rgb565(*p) for p in img.getdata()]

    linhas = []
    for i in range(0, len(px), 12):
        linhas.append("  " + ", ".join(f"0x{v:04X}" for v in px[i:i + 12]) + ",")

    SAIDA_CPP.write_text(
        "// Gerado por tools/converter_imagem.py a partir de "
        f"{entrada.name}. Nao edite a mao.\n"
        '#include "imagem_sir_inga.h"\n\n'
        f"const uint16_t IMG_SIR_INGA[{lado} * {lado}] PROGMEM = {{\n"
        + "\n".join(linhas)
        + "\n};\n"
    )
    SAIDA_H.write_text(
        "// Gerado por tools/converter_imagem.py. Nao edite a mao.\n"
        "#pragma once\n"
        "#include <Arduino.h>\n\n"
        f"constexpr int IMG_SIR_INGA_LARGURA = {lado};\n"
        f"constexpr int IMG_SIR_INGA_ALTURA = {lado};\n"
        "// RGB565, linha a linha. Desenhar com setSwapBytes(true).\n"
        "extern const uint16_t IMG_SIR_INGA[];\n"
    )
    print(f"{entrada.name} -> {lado}x{lado} RGB565 ({len(px) * 2} bytes)")


if __name__ == "__main__":
    main()
