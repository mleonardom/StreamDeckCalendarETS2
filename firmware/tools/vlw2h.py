#!/usr/bin/env python3
"""Convierte fuentes .vlw (Processing / TFT_eSPI smooth font) a headers C con
arrays PROGMEM, para consumirlos con TFT_eSPI::loadFont(const uint8_t array[]).

Ese overload toma la rama fs_font == false de drawGlyph() y lee los bitmaps con
pgm_read_byte desde flash mapeado, en vez de hacer ~2.800 lecturas VFS de 1 byte
por cada loadFont() como hace la variante que lee de SPIFFS.

Uso:
    python tools/vlw2h.py assets/fonts src/assets/fonts
"""

import os
import re
import struct
import sys

HEADER = """// Generado por tools/vlw2h.py -- NO EDITAR A MANO.
// Origen: {src} ({size} bytes)
// Glifos: {glyphs} | tamano en puntos: {pt} | ascent: {ascent}
#pragma once

#include <Arduino.h>

const uint8_t {symbol}[{size}] PROGMEM = {{
{body}}};
"""


def symbol_for(stem: str) -> str:
    """roboto-condensed-48 -> Font_RobotoCondensed48"""
    parts = re.split(r"[-_]", stem)
    out = []
    for p in parts:
        if p.isdigit():
            out.append(p)
        else:
            out.append(p[:1].upper() + p[1:].lower())
    return "Font_" + "".join(out)


def parse_header(data: bytes):
    if len(data) < 24:
        raise ValueError("archivo demasiado corto para ser un .vlw")
    glyphs, _version, pt, _pad, ascent, descent = struct.unpack_from(">IIIIiI", data, 0)
    metrics_end = 24 + glyphs * 28
    if metrics_end > len(data):
        raise ValueError(
            f"tabla de metricas truncada: necesita {metrics_end} bytes, hay {len(data)}"
        )
    if not (0 < glyphs < 10000):
        raise ValueError(f"glyph count implausible: {glyphs}")
    return glyphs, pt, ascent


def convert(src_path: str, dst_dir: str) -> tuple:
    data = open(src_path, "rb").read()
    glyphs, pt, ascent = parse_header(data)

    stem = os.path.splitext(os.path.basename(src_path))[0]
    symbol = symbol_for(stem)

    lines = []
    for i in range(0, len(data), 16):
        chunk = data[i : i + 16]
        lines.append("  " + "".join(f"0x{b:02X}," for b in chunk))
    body = "\n".join(lines) + "\n"

    dst_path = os.path.join(dst_dir, f"font_{stem.replace('-', '_')}.h")
    with open(dst_path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(
            HEADER.format(
                src=os.path.basename(src_path),
                size=len(data),
                glyphs=glyphs,
                pt=pt,
                ascent=ascent,
                symbol=symbol,
                body=body,
            )
        )
    return symbol, len(data), glyphs, dst_path


def main() -> int:
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    src_dir, dst_dir = sys.argv[1], sys.argv[2]
    os.makedirs(dst_dir, exist_ok=True)

    sources = sorted(
        os.path.join(src_dir, f) for f in os.listdir(src_dir) if f.endswith(".vlw")
    )
    if not sources:
        print(f"ERROR: no hay .vlw en {src_dir}", file=sys.stderr)
        return 1

    total = 0
    generated = []
    for src in sources:
        try:
            symbol, size, glyphs, dst = convert(src, dst_dir)
        except ValueError as exc:
            print(f"ERROR en {src}: {exc}", file=sys.stderr)
            return 1
        total += size
        generated.append(symbol)
        print(f"  {os.path.basename(src):24s} -> {symbol:28s} {size:6d} B  {glyphs:3d} glifos")

    print(f"\nTotal en flash: {total} bytes ({total / 1024:.1f} KB)")

    index = os.path.join(dst_dir, "fonts_all.h")
    with open(index, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("// Generado por tools/vlw2h.py -- NO EDITAR A MANO.\n#pragma once\n\n")
        for src in sources:
            stem = os.path.splitext(os.path.basename(src))[0].replace("-", "_")
            fh.write(f'#include "font_{stem}.h"\n')
    print(f"Indice: {index}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
