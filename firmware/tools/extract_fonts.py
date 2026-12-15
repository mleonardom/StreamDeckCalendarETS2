#!/usr/bin/env python3
"""Rescata el contenido del SPIFFS de un ESP32 ya flasheado y lo desempaca.

Se uso una sola vez para recuperar las fuentes .vlw del firmware DeskScreenP,
que solo existian en el SPIFFS del dispositivo (data/ estaba vacio y el
platformio.ini no tenia paso de subida de filesystem). Queda versionado para
poder repetir la operacion si hiciera falta.

    python tools/extract_fonts.py --port COM4 --out out/

Lee la tabla de particiones real desde 0x8000 en vez de asumir un layout, y de
ahi saca offset y tamano de la particion spiffs.
"""

import argparse
import glob
import os
import struct
import subprocess
import sys

PIO_HOME = os.path.join(os.path.expanduser("~"), ".platformio")
PYTHON = os.path.join(PIO_HOME, "penv", "Scripts", "python.exe")
ESPTOOL = os.path.join(PIO_HOME, "packages", "tool-esptoolpy", "esptool.py")
MKSPIFFS = os.path.join(
    PIO_HOME, "packages", "tool-mkspiffs", "mkspiffs_espressif32_arduino.exe"
)

PART_MAGIC = b"\xaa\x50"
TYPE_DATA = 0x01
SUBTYPE_SPIFFS = 0x82


def run(cmd):
    print("  $ " + " ".join(str(c) for c in cmd))
    subprocess.run(cmd, check=True)


def parse_partitions(path):
    """Devuelve [(name, type, subtype, offset, size)] de un volcado de tabla."""
    data = open(path, "rb").read()
    out = []
    for off in range(0, len(data), 32):
        entry = data[off : off + 32]
        if len(entry) < 32 or entry[:2] != PART_MAGIC:
            break
        ptype, psubtype = entry[2], entry[3]
        poffset, psize = struct.unpack_from("<II", entry, 4)
        name = entry[12:28].rstrip(b"\x00").decode("ascii", "replace")
        out.append((name, ptype, psubtype, poffset, psize))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", required=True, help="p.ej. COM4")
    ap.add_argument("--baud", default="921600")
    ap.add_argument("--out", default="out", help="directorio destino")
    args = ap.parse_args()

    for tool in (PYTHON, ESPTOOL, MKSPIFFS):
        if not os.path.exists(tool):
            print(f"ERROR: no se encuentra {tool}", file=sys.stderr)
            return 1

    work = os.path.abspath(args.out)
    os.makedirs(work, exist_ok=True)
    ptable = os.path.join(work, "ptable.bin")
    image = os.path.join(work, "spiffs.bin")
    unpacked = os.path.join(work, "files")
    os.makedirs(unpacked, exist_ok=True)

    print("[1/3] Leyendo tabla de particiones (0x8000)")
    run([PYTHON, ESPTOOL, "--port", args.port, "--baud", args.baud,
         "read_flash", "0x8000", "0xc00", ptable])

    parts = parse_partitions(ptable)
    if not parts:
        print("ERROR: tabla de particiones ilegible", file=sys.stderr)
        return 1
    print("      particiones encontradas:")
    for name, ptype, psub, poff, psize in parts:
        print(f"        {name:10s} type={ptype:#04x} sub={psub:#04x} "
              f"@ {poff:#08x} size={psize:#08x} ({psize // 1024}K)")

    spiffs = next(
        (p for p in parts if p[1] == TYPE_DATA and p[2] == SUBTYPE_SPIFFS), None
    )
    if spiffs is None:
        print("ERROR: no hay particion spiffs en la tabla", file=sys.stderr)
        return 1
    _, _, _, offset, size = spiffs
    print(f"[2/3] Volcando spiffs @ {offset:#x} ({size} bytes)")
    run([PYTHON, ESPTOOL, "--port", args.port, "--baud", args.baud,
         "read_flash", hex(offset), hex(size), image])

    print("[3/3] Desempacando")
    run([MKSPIFFS, "-u", unpacked, "-b", "4096", "-p", "256", "-s", hex(size), image])

    found = sorted(os.path.basename(f) for f in glob.glob(os.path.join(unpacked, "*")))
    print(f"\nArchivos recuperados en {unpacked}:")
    for f in found:
        full = os.path.join(unpacked, f)
        print(f"  {f:26s} {os.path.getsize(full):7d} B")

    vlw = [f for f in found if f.endswith(".vlw")]
    print(f"\n{len(vlw)} fuentes .vlw. Copialas a assets/fonts/ y luego:")
    print("  python tools/vlw2h.py assets/fonts src/assets/fonts")
    return 0


if __name__ == "__main__":
    sys.exit(main())
