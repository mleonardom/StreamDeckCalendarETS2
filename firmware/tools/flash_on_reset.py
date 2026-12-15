"""Espera a que la placa se reinicie y graba en cuanto reaparece el puerto.

Rodeo para un fallo de Windows con el USB-Serial-JTAG del S3: un rato despues
de arrancar, el COM del programa en marcha deja de admitir configuracion
("Uno de los dispositivos conectados al sistema no funciona", error 31), pero
justo tras un reinicio si funciona. Pulsar RESET con esto esperando basta.

    python tools/flash_on_reset.py sd-diag
"""
import subprocess
import sys
import time

import serial.tools.list_ports

env = sys.argv[1] if len(sys.argv) > 1 else "sd-diag"
pio = sys.argv[2] if len(sys.argv) > 2 else "pio"


def port():
    for p in serial.tools.list_ports.comports():
        if "303A" in p.hwid.upper():
            return p.device
    return None


print("[flash] esperando a que desaparezca el puerto (pulsa RESET)...", flush=True)
t0 = time.time()
while port() is not None:
    if time.time() - t0 > 120:
        sys.exit("[flash] nadie pulso RESET en 2 minutos")
    time.sleep(0.05)
while (p := port()) is None:
    time.sleep(0.05)
print(f"[flash] vuelve como {p}: grabando", flush=True)
sys.exit(subprocess.call([pio, "run", "-e", env, "-t", "upload", "--upload-port", p]))
