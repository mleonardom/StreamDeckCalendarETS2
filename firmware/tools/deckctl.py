"""deckctl: app minima de linea de ordenes para la Deck de DeskScreen02.

Habla con la placa por el canal HID vendor (ver docs/protocolo-usb.md). Sirve
para probar el firmware y como referencia para la app de Windows.

Requisitos:  pip install hidapi pillow

    python tools/deckctl.py info
    python tools/deckctl.py push-config tools/deck.example.json
    python tools/deckctl.py get-config [salida.json]
    python tools/deckctl.py icon notepad imagen.png [--reload]
    python tools/deckctl.py ls [/icons]
    python tools/deckctl.py rm /icons/notepad.bin
    python tools/deckctl.py reload
    python tools/deckctl.py listen [--run]

`listen --run` hace de app: mantiene la conexion (HELLO cada 2 s), lee
/deck.json de la placa y ejecuta las acciones `launch` y `text` cuando se
pulsan sus teclas o se giran sus encoders.
"""
import argparse
import json
import os
import struct
import subprocess
import sys
import time
import zlib

VID, PID = 0x303A, 0x1001
USAGE_PAGE = 0xFF00
REPORT_ID = 6
FRAME = 63
PAYLOAD = 60

# Ordenes
HELLO, FILE_BEGIN, FILE_DATA, FILE_END, FILE_DELETE, FILE_LIST, FILE_READ, RELOAD = (
    0x01, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x20)
# Respuestas y avisos
ACK, HELLO_REPLY, LIST_ENTRY, READ_DATA, EVENT_KEY, EVENT_ENCODER = (
    0x80, 0x81, 0x94, 0x95, 0xA0, 0xA1)

STATUS = {0: "ok", 1: "peticion mal formada", 2: "ruta no permitida", 3: "error de E/S",
          4: "CRC o tamano no coinciden", 5: "sin sistema de archivos",
          6: "configuracion no valida", 7: "orden desconocida", 8: "trozo fuera de orden"}
ACTION_TYPES = ["none", "hotkey", "media", "page", "mqtt", "launch", "text"]
ENC_INPUTS = ["left", "right", "press"]

ICON = 80


class DeckError(Exception):
    pass


class Deck:
    def __init__(self):
        try:
            import hid
        except ImportError:
            sys.exit("Falta hidapi:  pip install hidapi")
        path = None
        for d in hid.enumerate(VID, PID):
            if d.get("usage_page") == USAGE_PAGE:
                path = d["path"]
                break
        if path is None:
            sys.exit("No encuentro la placa (VID 303A, pagina de uso FF00). Conectada y con el firmware TinyUSB?")
        self.dev = hid.device()
        self.dev.open_path(path)
        self.seq = 0
        self.events = []

    # -- tramas -------------------------------------------------------------

    def send(self, cmd, payload=b""):
        assert len(payload) <= PAYLOAD
        self.seq = (self.seq + 1) & 0xFF
        frame = bytes([cmd, self.seq, len(payload)]) + payload
        frame += bytes(FRAME - len(frame))
        self.dev.write(bytes([REPORT_ID]) + frame)
        return self.seq

    def recv(self, timeout_ms=1000):
        data = self.dev.read(64, timeout_ms)
        if not data:
            return None
        data = bytes(data)
        # Windows devuelve el ID de informe delante; otros sistemas, segun.
        if len(data) == FRAME + 1 and data[0] == REPORT_ID:
            data = data[1:]
        cmd, seq, ln = data[0], data[1], min(data[2], PAYLOAD)
        return cmd, seq, data[3:3 + ln]

    def request(self, cmd, payload=b"", timeout_ms=3000):
        """Manda una orden y espera su ACK. Devuelve (datos_extra_del_ack, tramas_intermedias)."""
        seq = self.send(cmd, payload)
        frames = []
        deadline = time.time() + timeout_ms / 1000
        while time.time() < deadline:
            r = self.recv(200)
            if r is None:
                continue
            rcmd, rseq, data = r
            if rcmd in (EVENT_KEY, EVENT_ENCODER):
                self.events.append((rcmd, data))
                continue
            if rseq != seq:
                continue
            if rcmd == ACK:
                if data[0] != cmd:
                    continue
                status = data[1]
                if status != 0:
                    msg = data[2:].split(b"\0")[0].decode("utf-8", "replace")
                    raise DeckError(f"orden 0x{cmd:02X}: {STATUS.get(status, status)} {msg}".strip())
                return data[2:], frames
            frames.append((rcmd, data))
            if rcmd == HELLO_REPLY:
                return data, frames
        raise DeckError(f"orden 0x{cmd:02X}: sin respuesta")

    # -- ordenes --------------------------------------------------------------

    def hello(self):
        data, _ = self.request(HELLO)
        proto, cols, rows, icon, pages, from_file = data[:6]
        total, used = struct.unpack_from("<II", data, 6)
        name = data[14:].split(b"\0")[0].decode()
        return dict(name=name, proto=proto, cols=cols, rows=rows, icon=icon, pages=pages,
                    from_file=bool(from_file), fs_total=total, fs_used=used)

    def put_file(self, path, blob, progress=True):
        crc = zlib.crc32(blob) & 0xFFFFFFFF
        self.request(FILE_BEGIN, struct.pack("<II", len(blob), crc) + path.encode() + b"\0")
        step = PAYLOAD - 4
        for off in range(0, len(blob), step):
            self.request(FILE_DATA, struct.pack("<I", off) + blob[off:off + step])
            if progress and len(blob) > 4096 and sys.stdout.isatty():
                print(f"\r  {path}: {min(off + step, len(blob)) * 100 // len(blob)}%", end="", flush=True)
        self.request(FILE_END)
        if progress and len(blob) > 4096 and sys.stdout.isatty():
            print()

    def get_file(self, path):
        extra, frames = self.request(FILE_READ, path.encode() + b"\0", timeout_ms=10000)
        size, crc = struct.unpack_from("<II", extra)
        out = bytearray()
        for cmd, data in frames:
            if cmd == READ_DATA:
                off = struct.unpack_from("<I", data)[0]
                if off != len(out):
                    raise DeckError("lectura: trozo fuera de orden")
                out += data[4:]
        if len(out) != size or (zlib.crc32(out) & 0xFFFFFFFF) != crc:
            raise DeckError("lectura: CRC o tamano no coinciden")
        return bytes(out)

    def ls(self, path):
        _, frames = self.request(FILE_LIST, path.encode() + b"\0")
        out = []
        for cmd, data in frames:
            if cmd == LIST_ENTRY:
                size = struct.unpack_from("<I", data)[0]
                out.append((data[4:].split(b"\0")[0].decode(), None if size == 0xFFFFFFFF else size))
        return out

    def rm(self, path):
        self.request(FILE_DELETE, path.encode() + b"\0")

    def reload(self):
        self.request(RELOAD)


# ---------------------------------------------------------------------------
# Iconos
# ---------------------------------------------------------------------------

def make_icon(image_path):
    """Imagen cualquiera -> 80x80 RGB565, byte bajo primero (formato de la placa)."""
    try:
        from PIL import Image, ImageOps
    except ImportError:
        sys.exit("Falta Pillow:  pip install pillow")
    img = Image.open(image_path).convert("RGBA")
    # Las transparencias se ven sobre negro.
    bg = Image.new("RGBA", img.size, (0, 0, 0, 255))
    img = Image.alpha_composite(bg, img).convert("RGB")
    img = ImageOps.pad(img, (ICON, ICON), color=(0, 0, 0))
    raw = img.tobytes()  # RGB, 3 bytes por pixel
    out = bytearray()
    for i in range(0, len(raw), 3):
        r, g, b = raw[i], raw[i + 1], raw[i + 2]
        out += struct.pack("<H", ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3))
    return bytes(out)


# ---------------------------------------------------------------------------
# Acciones de la app
# ---------------------------------------------------------------------------

def type_text(text):
    """Escribe texto con SendInput en modo Unicode: no depende de la distribucion del teclado."""
    if os.name != "nt":
        print(f"  (texto, solo en Windows): {text!r}")
        return
    import ctypes
    from ctypes import wintypes

    KEYEVENTF_UNICODE, KEYEVENTF_KEYUP, INPUT_KEYBOARD = 0x0004, 0x0002, 1

    class KEYBDINPUT(ctypes.Structure):
        _fields_ = [("wVk", wintypes.WORD), ("wScan", wintypes.WORD), ("dwFlags", wintypes.DWORD),
                    ("time", wintypes.DWORD), ("dwExtraInfo", ctypes.POINTER(ctypes.c_ulong))]

    class INPUT(ctypes.Structure):
        class _U(ctypes.Union):
            _fields_ = [("ki", KEYBDINPUT), ("_pad", ctypes.c_byte * 32)]
        _anonymous_ = ("u",)
        _fields_ = [("type", wintypes.DWORD), ("u", _U)]

    def send(vk, scan, flags):
        inp = INPUT(type=INPUT_KEYBOARD)
        inp.ki = KEYBDINPUT(vk, scan, flags, 0, None)
        arr = (INPUT * 1)(inp)
        ctypes.windll.user32.SendInput(1, arr, ctypes.sizeof(INPUT))

    VK_RETURN, VK_TAB = 0x0D, 0x09
    # Caracter a caracter y con una pausa: de golpe, el Bloc de notas de
    # Windows 11 pierde caracteres. Saltos de linea y tabuladores van como
    # teclas (en modo Unicode no hacen nada en muchas aplicaciones).
    for ch in text.replace("\r\n", "\n"):
        if ch in "\n\t":
            vk = VK_RETURN if ch == "\n" else VK_TAB
            send(vk, 0, 0)
            send(vk, 0, KEYEVENTF_KEYUP)
        else:
            for unit in struct.unpack(f"<{len(ch.encode('utf-16-le')) // 2}H", ch.encode("utf-16-le")):
                send(0, unit, KEYEVENTF_UNICODE)
                send(0, unit, KEYEVENTF_UNICODE | KEYEVENTF_KEYUP)
        time.sleep(0.01)


def run_action(action):
    t = action.get("type")
    if t == "launch":
        path, args = action.get("path", ""), action.get("args", [])
        print(f"  -> abrir {path} {args}")
        if isinstance(args, str):
            args = [args]
        try:
            if args:
                subprocess.Popen([path, *args])
            elif os.name == "nt":
                os.startfile(path)  # vale para programas, documentos y URLs
            else:
                subprocess.Popen([path])
        except OSError as e:
            print(f"  !! no se pudo abrir: {e}")
    elif t == "text":
        print(f"  -> escribir {action.get('text', '')!r}")
        type_text(action.get("text", ""))


# ---------------------------------------------------------------------------
# Linea de ordenes
# ---------------------------------------------------------------------------

def cmd_listen(deck, run):
    config = None
    if run:
        try:
            config = json.loads(deck.get_file("/deck.json"))
            print("Configuracion leida de la placa (/deck.json).")
        except DeckError as e:
            print(f"No se pudo leer /deck.json de la placa ({e}): las acciones launch/text no se ejecutaran.")
    print("Escuchando (Ctrl+C para salir)...")
    last_hello = 0
    try:
        while True:
            if time.time() - last_hello > 2:
                deck.hello()
                last_hello = time.time()
            events, deck.events = deck.events, []
            r = deck.recv(100)
            if r and r[0] in (EVENT_KEY, EVENT_ENCODER):
                events.append((r[0], r[2]))
            for cmd, data in events:
                if cmd == EVENT_KEY:
                    page, key, atype, longp = data[:4]
                    print(f"tecla: pagina {page + 1} tecla {key + 1} ({ACTION_TYPES[atype]}){' larga' if longp else ''}")
                    if config:
                        try:
                            run_action(config["pages"][page]["keys"][key]["action"])
                        except (IndexError, KeyError, TypeError):
                            pass
                else:
                    page, enc, inp, atype = data[:4]
                    print(f"encoder: pagina {page + 1} encoder {enc + 1} {ENC_INPUTS[inp]} ({ACTION_TYPES[atype]})")
                    if config:
                        try:
                            run_action(config["pages"][page]["encoders"][enc][ENC_INPUTS[inp]])
                        except (IndexError, KeyError, TypeError):
                            pass
    except KeyboardInterrupt:
        pass


def main():
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("info")
    p = sub.add_parser("push-config"); p.add_argument("file")
    p = sub.add_parser("get-config"); p.add_argument("out", nargs="?")
    p = sub.add_parser("icon"); p.add_argument("name"); p.add_argument("image"); p.add_argument("--reload", action="store_true")
    p = sub.add_parser("ls"); p.add_argument("path", nargs="?", default="/")
    p = sub.add_parser("rm"); p.add_argument("path")
    sub.add_parser("reload")
    p = sub.add_parser("listen"); p.add_argument("--run", action="store_true")
    a = ap.parse_args()

    deck = Deck()
    try:
        if a.cmd == "info":
            i = deck.hello()
            print(f"{i['name']} (protocolo {i['proto']})")
            print(f"  rejilla {i['cols']}x{i['rows']}, iconos de {i['icon']}x{i['icon']}")
            print(f"  {i['pages']} paginas, configuracion {'de /deck.json' if i['from_file'] else 'embebida'}")
            print(f"  LittleFS: {i['fs_used'] // 1024} KB usados de {i['fs_total'] // 1024} KB")
        elif a.cmd == "push-config":
            blob = open(a.file, "rb").read()
            json.loads(blob)  # que al menos sea JSON antes de mandarlo
            deck.put_file("/deck.json", blob)
            deck.reload()
            print(f"Configuracion subida ({len(blob)} bytes) y recargada.")
        elif a.cmd == "get-config":
            blob = deck.get_file("/deck.json")
            if a.out:
                open(a.out, "wb").write(blob)
                print(f"Guardado en {a.out} ({len(blob)} bytes).")
            else:
                print(blob.decode())
        elif a.cmd == "icon":
            blob = make_icon(a.image)
            deck.put_file(f"/icons/{a.name}.bin", blob)
            print(f"Icono '{a.name}' subido.")
            if a.reload:
                deck.reload()
        elif a.cmd == "ls":
            for name, size in deck.ls(a.path):
                print(f"  {name}/" if size is None else f"  {name}  {size} B")
        elif a.cmd == "rm":
            deck.rm(a.path)
            print("Borrado.")
        elif a.cmd == "reload":
            deck.reload()
            print("Recargado.")
        elif a.cmd == "listen":
            cmd_listen(deck, a.run)
    except DeckError as e:
        sys.exit(f"Error: {e}")


if __name__ == "__main__":
    main()
