#!/usr/bin/env python3
"""Genera fuentes .vlw (formato smooth font de Processing / TFT_eSPI) desde un
TTF/OTF, con subconjunto de glifos.

Sustituye a Tools/Create_Smooth_Font de TFT_eSPI, que es un sketch de Processing
y exige tener esa IDE instalada y ejecutar una GUI a mano. Aqui la generacion es
reproducible: el subconjunto y el tamano viven en tools/fonts.txt y regenerar es
un comando.

    python tools/ttf2vlw.py                     # regenera todo desde fonts.txt
    python tools/ttf2vlw.py --list              # muestra que generaria

Formato del .vlw, tomado del lector de la libreria
(lib/TFT_eSPI/Extensions/Smooth_font.cpp:128-245). Todo int32 BIG-ENDIAN:

    Cabecera (24 B): gCount, version, size, (descartado), ascent, descent
    Metricas (28 B x glifo): unicode, height, width, xAdvance, dY, dX, (ignorado)
    Mapas: width*height bytes de alfa de 8 bits por glifo, en el mismo orden

    dX es el desplazamiento del borde izquierdo del mapa respecto al cursor.
    dY es la distancia de la LINEA BASE al borde superior del mapa; la libreria
    pinta el mapa en (cursorY + maxAscent - dY).

La libreria lee height, width y xAdvance como uint8_t y dX como int8_t, asi que
hay limites duros que se comprueban abajo. Ese es el techo real del tamano de
fuente: por encima de unos 150 px los glifos anchos empiezan a no caber.

AVISO sobre el descent: algunos .vlw de terceros traen el descent negativo en la
cabecera y TFT_eSPI lo guarda en un campo sin signo, con lo que fontHeight()
devuelve un valor corto y el texto sale recortado por abajo. Aqui el descent se
calcula de las metricas reales y siempre sale positivo, asi que las fuentes
generadas con esta herramienta no tienen ese problema.
"""

import argparse
import os
import struct
import sys

try:
    from PIL import Image, ImageDraw, ImageFont
except ImportError:
    sys.exit("Falta Pillow. Instalalo en el venv de PlatformIO:\n"
             "  %USERPROFILE%\\.platformio\\penv\\Scripts\\python.exe -m pip install pillow")

VLW_VERSION = 11
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)


def be32(v):
    """int32 big-endian, con signo para dX/dY."""
    return struct.pack(">i", int(v))


class Glyph:
    __slots__ = ("code", "w", "h", "advance", "dx", "dy", "bitmap")


def render_glyph(font, ch, ascent, descent, pad):
    """Devuelve un Glyph con metricas relativas a la linea base.

    Se dibuja con ancla 'la' (izquierda / linea de ascendente), asi la linea
    base queda en y = pad + ascent y las metricas salen de la caja de tinta
    real, no de las cajas nominales de la fuente (que incluyen relleno).
    """
    g = Glyph()
    g.code = ord(ch)
    g.advance = int(round(font.getlength(ch)))

    box_w = max(1, g.advance + 4 * pad)
    box_h = ascent + descent + 2 * pad
    img = Image.new("L", (box_w, box_h), 0)
    ImageDraw.Draw(img).text((pad, pad), ch, font=font, fill=255, anchor="la")

    ink = img.getbbox()
    if ink is None:  # espacio y demas glifos sin tinta
        g.w = g.h = g.dx = g.dy = 0
        g.bitmap = b""
        return g

    x0, y0, x1, y1 = ink
    g.w = x1 - x0
    g.h = y1 - y0
    g.dx = x0 - pad
    g.dy = (pad + ascent) - y0
    g.bitmap = img.crop(ink).tobytes()
    return g


def build(font_path, variation, size, chars, out_path):
    font = ImageFont.truetype(font_path, size)
    if variation:
        try:
            font.set_variation_by_name(variation)
        except Exception as exc:
            raise SystemExit(f"ERROR: no se pudo aplicar la variacion {variation!r}: {exc}")

    ascent, descent = font.getmetrics()
    pad = max(8, size // 2)

    glyphs = []
    seen = set()
    for ch in chars:  # se respeta el orden dado: la libreria busca linealmente
        if ch in seen:
            continue
        seen.add(ch)
        g = render_glyph(font, ch, ascent, descent, pad)

        if g.w > 255 or g.h > 255 or g.advance > 255:
            raise SystemExit(
                f"ERROR: el glifo {ch!r} mide {g.w}x{g.h} avance {g.advance}; la libreria "
                f"guarda estos campos en uint8_t. Reduce el tamano o usa una fuente mas estrecha.")
        if not -128 <= g.dx <= 127:
            raise SystemExit(f"ERROR: dX={g.dx} del glifo {ch!r} no cabe en int8_t.")
        glyphs.append(g)

    if not glyphs:
        raise SystemExit("ERROR: subconjunto vacio.")

    # La libreria recalcula estos dos a partir de las metricas, pero se escriben
    # coherentes para que fontHeight() sea correcto desde el primer momento.
    max_ascent = max(g.dy for g in glyphs)
    max_descent = max(g.h - g.dy for g in glyphs)

    out = bytearray()
    out += be32(len(glyphs)) + be32(VLW_VERSION) + be32(size)
    out += be32(0) + be32(max_ascent) + be32(max_descent)
    for g in glyphs:
        out += (be32(g.code) + be32(g.h) + be32(g.w) + be32(g.advance) +
                be32(g.dy) + be32(g.dx) + be32(0))
    for g in glyphs:
        out += g.bitmap

    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    with open(out_path, "wb") as fh:
        fh.write(out)

    return len(glyphs), len(out), max_ascent, max_descent


def read_manifest(path):
    """Formato por linea:  salida.vlw | ruta.ttf | variacion | tamano | glifos

    La variacion puede ir vacia. Los glifos van literales, sin comillas.
    """
    entries = []
    with open(path, encoding="utf-8") as fh:
        for lineno, raw in enumerate(fh, 1):
            line = raw.rstrip("\n")
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            parts = [p.strip() for p in line.split("|")]
            if len(parts) != 5:
                raise SystemExit(f"{path}:{lineno}: se esperaban 5 campos separados por |")
            name, ttf, variation, size, chars = parts
            entries.append((name, ttf, variation, int(size), chars))
    return entries


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--manifest", default=os.path.join(HERE, "fonts.txt"))
    ap.add_argument("--outdir", default=os.path.join(ROOT, "assets", "fonts"))
    ap.add_argument("--list", action="store_true", help="solo mostrar que se generaria")
    args = ap.parse_args()

    entries = read_manifest(args.manifest)
    total = 0
    for name, ttf, variation, size, chars in entries:
        out_path = os.path.join(args.outdir, name)
        if args.list:
            print(f"  {name:24s} {os.path.basename(ttf)} {variation or '(por defecto)'} "
                  f"{size}px  {len(set(chars))} glifos")
            continue
        if not os.path.isfile(ttf):
            raise SystemExit(f"ERROR: no existe la fuente {ttf}")
        count, nbytes, asc, desc = build(ttf, variation, size, chars, out_path)
        total += nbytes
        print(f"  {name:24s} {count:3d} glifos  {nbytes:7d} B  "
              f"ascent={asc} descent={desc} alto={asc + desc}px")

    if not args.list:
        print(f"\nTotal: {total} bytes ({total / 1024:.1f} KB)")
        print("Siguiente paso: python tools/vlw2h.py assets/fonts src/assets/fonts")
    return 0


if __name__ == "__main__":
    sys.exit(main())
