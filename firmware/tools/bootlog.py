"""Captura el log de arranque por el USB-Serial-JTAG (entorno sd-diag).

Abre el puerto, reinicia la placa por RTS (como esptool) y vuelca lo que llegue
durante N segundos. Sirve aunque el firmware se reinicie en bucle: ese puerto
es hardware y no se cae con el programa.

    python tools/bootlog.py COM3 [segundos] [ordenes]

`ordenes` son caracteres a mandar a los 6 s (p.ej. "il" para escaneo I2C y luz).
"""
import sys
import time

import serial

port = sys.argv[1]
secs = float(sys.argv[2]) if len(sys.argv) > 2 else 15
cmds = sys.argv[3] if len(sys.argv) > 3 else ""

s = serial.Serial()
s.port = port
s.baudrate = 115200
s.timeout = 0.1
s.dtr = False
s.rts = False
s.open()
# Reinicio: EN a bajo por RTS con IO0 libre (DTR bajo) -> arranca la app.
s.setDTR(False)
s.setRTS(True)
time.sleep(0.1)
s.setRTS(False)

t0 = time.time()
sent = False
buf = b""
while time.time() - t0 < secs:
    try:
        chunk = s.read(512)
    except serial.SerialException as e:
        print(f"\n[bootlog] puerto perdido a {time.time() - t0:.1f} s: {e}")
        break
    if chunk:
        sys.stdout.write(chunk.decode("utf-8", "replace"))
        sys.stdout.flush()
    if cmds and not sent and time.time() - t0 > 6:
        for c in cmds:
            s.write(c.encode())
            time.sleep(0.5)
        sent = True
s.close()
