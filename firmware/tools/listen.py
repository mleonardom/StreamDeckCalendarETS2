"""Escucha un puerto serie durante N segundos, reconectando si se cae.

Pensado para el USB del ESP32-S3: al pulsar RESET el puerto desaparece y vuelve.
A los 8 s de recibir datos manda `ordenes` (p.ej. "il").

    python tools/listen.py COM3 60 il
    python tools/listen.py auto 60 il    # busca el puerto del ESP32-S3 (VID 303A)

"auto" hace falta porque Windows le da otro nombre de COM segun este en modo
descarga o ejecutando el programa.
"""
import sys
sys.stdout.reconfigure(encoding="utf-8", errors="replace")
import time

import serial
import serial.tools.list_ports


def resolve(name):
    if name != "auto":
        return name
    for p in serial.tools.list_ports.comports():
        if "303A" in p.hwid.upper():
            return p.device
    return None

port, secs = sys.argv[1], float(sys.argv[2])
cmds = sys.argv[3] if len(sys.argv) > 3 else ""
t0 = time.time()
first = None
sent = False
s = None
while time.time() - t0 < secs:
    if s is None:
        dev = resolve(port)
        if dev is None:
            time.sleep(0.2)
            continue
        try:
            s = serial.Serial(dev, 115200, timeout=0.2)
            print(f"\n[listen] {dev} abierto a {time.time() - t0:.1f} s", flush=True)
        except serial.SerialException:
            time.sleep(0.2)
            continue
    try:
        d = s.read(512)
    except serial.SerialException:
        print(f"\n[listen] puerto perdido a {time.time() - t0:.1f} s", flush=True)
        s = None
        continue
    if d:
        if first is None:
            first = time.time()
        sys.stdout.write(d.decode("utf-8", "replace"))
        sys.stdout.flush()
    if cmds and not sent and first and time.time() - first > 8:
        for c in cmds:
            s.write(c.encode())
            time.sleep(0.6)
        sent = True
print("\n[listen] fin", flush=True)
