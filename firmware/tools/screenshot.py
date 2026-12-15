"""Pide un volcado de pantalla al firmware y lo guarda como PNG."""
import sys, time, struct, zlib, serial

port = sys.argv[1]
out = sys.argv[2]

s = serial.Serial(port, 115200, timeout=1)
time.sleep(0.3)
s.reset_input_buffer()
s.write(b'S')
s.flush()

# esperar la cabecera
hdr = b''
deadline = time.time() + 15
while time.time() < deadline:
    c = s.read(1)
    if not c:
        continue
    hdr += c
    if hdr.endswith(b'\n'):
        if b'DUMP ' in hdr:
            line = hdr[hdr.index(b'DUMP '):].strip()
            break
        hdr = b''
else:
    print('sin cabecera DUMP'); sys.exit(1)

_, w, h = line.split()
w, h = int(w), int(h)
need = w * h * 2
print(f'recibiendo {w}x{h} ({need} bytes)...')

buf = bytearray()
deadline = time.time() + 90
while len(buf) < need and time.time() < deadline:
    chunk = s.read(min(8192, need - len(buf)))
    if chunk:
        buf += chunk
s.close()

if len(buf) < need:
    print(f'incompleto: {len(buf)}/{need}'); sys.exit(1)

# RGB565 big-endian -> RGB888
rows = []
i = 0
for y in range(h):
    row = bytearray(b'\x00')  # filtro PNG "None"
    for x in range(w):
        v = (buf[i] << 8) | buf[i + 1]
        i += 2
        r = (v >> 11) & 0x1F
        g = (v >> 5) & 0x3F
        b = v & 0x1F
        row += bytes(((r * 255 + 15) // 31, (g * 255 + 31) // 63, (b * 255 + 15) // 31))
    rows.append(bytes(row))

raw = zlib.compress(b''.join(rows), 6)

def chunk(tag, data):
    return (struct.pack('>I', len(data)) + tag + data +
            struct.pack('>I', zlib.crc32(tag + data) & 0xffffffff))

png = (b'\x89PNG\r\n\x1a\n' +
       chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) +
       chunk(b'IDAT', raw) +
       chunk(b'IEND', b''))

open(out, 'wb').write(png)
print('guardado', out)
