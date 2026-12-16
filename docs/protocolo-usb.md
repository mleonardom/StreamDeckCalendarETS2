# Protocolo USB entre la placa y la app de Windows

Este documento es el **contrato** entre el firmware (`firmware/src/usb/HostLink.cpp`) y la app de Windows
(`app/`). Cualquier cambio en un lado obliga a cambiar el otro y este documento. La implementación de
referencia del lado del PC es [`firmware/tools/deckctl.py`](../firmware/tools/deckctl.py).

Versión del protocolo: **1**.

## 1. Transporte

La placa es un USB compuesto (TinyUSB): puerto serie (log), teclado HID, control multimedia HID y un
**HID vendor**, que es el canal con la app.

| Dato | Valor |
|---|---|
| VID / PID | `0x303A` / `0x1001` |
| Nombre del producto | `DeskScreen02` |
| Página de uso del HID vendor | `0xFF00` |
| ID de informe | `6` |
| Tamaño del informe | 63 bytes, en las dos direcciones |

En Windows cada colección HID es un dispositivo aparte: hay que elegir el que tenga la página de uso `0xFF00`.
Al escribir se manda el ID de informe delante (64 bytes en total). Al leer, Windows también lo devuelve
delante; si el primer byte es `6` y llegan 64 bytes, se descarta.

## 2. Trama

Las 63 bytes de cada informe:

| Byte | Contenido |
|---|---|
| 0 | Orden (o tipo de respuesta) |
| 1 | Secuencia: la pone la app; la placa la repite en todo lo que responde a esa orden |
| 2 | Longitud de los datos, 0-60 |
| 3-62 | Datos (lo que sobra, a cero) |

Los enteros van en **little-endian**. Las cadenas, en UTF-8 y terminadas en `\0`.

**Una orden cada vez:** la app manda una orden y espera su `ACK` (o la respuesta que corresponda) antes de
mandar la siguiente. Es el control de flujo: la placa escribe en flash y no tiene un búfer grande.

## 3. Órdenes de la app

| Orden | Nombre | Datos | Respuesta |
|---|---|---|---|
| `0x01` | HELLO | — | `0x81` HELLO_REPLY |
| `0x10` | FILE_BEGIN | `u32` tamaño, `u32` CRC-32, ruta | ACK |
| `0x11` | FILE_DATA | `u32` posición, hasta 56 bytes | ACK |
| `0x12` | FILE_END | — | ACK |
| `0x13` | FILE_DELETE | ruta | ACK (también si no existía) |
| `0x14` | FILE_LIST | carpeta (`/` o `/icons`) | N × `0x94` y ACK con `u32` N |
| `0x15` | FILE_READ | ruta | N × `0x95` y ACK con `u32` tamaño, `u32` CRC-32 |
| `0x20` | RELOAD | — | ACK; si falla, el motivo en texto |

### HELLO_REPLY (`0x81`)

| Byte | Contenido |
|---|---|
| 0 | Versión del protocolo (`1`) |
| 1, 2 | Columnas y filas de la rejilla (5, 3) |
| 3 | Lado de los iconos en píxeles (80) |
| 4 | Número de páginas cargadas |
| 5 | `1` si la configuración viene de `/deck.json`; `0` si es la embebida |
| 6-9 | `u32` bytes totales de LittleFS |
| 10-13 | `u32` bytes usados |
| 14- | Nombre del dispositivo |

La app debe mandar **HELLO cada 2 s**. La placa considera la app conectada si ha recibido algo en los
últimos 5 s; lo muestra en su franja ("APP") y, si no lo está, las teclas que necesitan a la app suenan a
error.

### ACK (`0x80`)

| Byte | Contenido |
|---|---|
| 0 | Orden a la que responde |
| 1 | Estado (tabla de abajo) |
| 2- | Datos extra (FILE_LIST, FILE_READ) o, si hay error, un texto que lo explica |

| Estado | Significado |
|---|---|
| 0 | Correcto |
| 1 | Petición mal formada |
| 2 | Ruta no permitida |
| 3 | Error de lectura o escritura |
| 4 | El CRC o el tamaño no coinciden |
| 5 | No hay sistema de archivos |
| 6 | La configuración no es válida (RELOAD) |
| 7 | Orden desconocida |
| 8 | Trozo fuera de orden |

### Subir un archivo

```
FILE_BEGIN(tamaño, crc32, "/icons/notepad.bin")  -> ACK
FILE_DATA(0,   56 bytes)                          -> ACK
FILE_DATA(56,  56 bytes)                          -> ACK
...
FILE_END                                          -> ACK
```

- **CRC-32:** el estándar (el de `zlib.crc32`; en .NET, `System.IO.Hashing.Crc32`) del archivo completo.
- **Orden de los trozos:** tienen que llegar en orden; si no, la subida se cancela con el estado 8.
- **Archivo temporal:** la placa escribe en `<ruta>.tmp` y **solo** al final, si el tamaño y el CRC
  coinciden, sustituye el archivo. Una subida cortada no estropea nada.
- **Rutas que se pueden escribir o borrar:** `/deck.json` e `/icons/<nombre>.bin`, con un nombre de 1 a
  20 caracteres `[a-z0-9_-]`. Tamaño máximo: 512 KB.
- **Recargar:** subir `/deck.json` no lo aplica. Hay que mandar **RELOAD**, que valida el JSON. Si no vale,
  responde con el estado 6 y el motivo (p. ej. `pagina 3 tecla 5: hotkey 'win+.' no valido`), y la placa
  **sigue con la configuración anterior**. Los iconos también se vuelven a leer con RELOAD.

### Leer y listar

- **FILE_READ:** la placa responde con tramas `0x95` (`u32` posición + datos) y termina con un ACK que
  lleva el tamaño y el CRC, para comprobar la lectura.
- **FILE_LIST:** responde con una trama `0x94` por entrada (`u32` tamaño, o `0xFFFFFFFF` si es una carpeta,
  y el nombre) y un ACK con el número de entradas.

## 4. Avisos de la placa

Solo se mandan si la app está conectada. Llevan la secuencia 0.

| Aviso | Datos |
|---|---|
| `0xA0` tecla | página, tecla (0-14), tipo de acción, `1` si fue pulsación larga (≥ 1 s) |
| `0xA1` encoder | página, encoder (0-1), entrada (0 izquierda, 1 derecha, 2 pulsar), tipo de acción |

Páginas, teclas y encoders empiezan en 0. Tipos de acción: 0 `none`, 1 `hotkey`, 2 `media`, 3 `page`,
4 `mqtt`, 5 `launch`, 6 `text`.

La placa avisa de **todas** las teclas, pero solo espera que la app actúe en `launch` y `text`. Las demás ya
las ha hecho ella. Para saber qué abrir o escribir, la app consulta **su copia de `deck.json`**: o la que
subió, o la que lee con FILE_READ al conectarse.

## 5. `/deck.json`

```json
{
  "pages": [
    {
      "name": "Inicio",
      "keys": [
        {"label": "Escritorio", "hint": "Win+D", "color": "#2F6FB0", "action": {"type": "hotkey", "keys": "win+d"}},
        {"label": "Bloc notas", "icon": "notepad", "action": {"type": "launch", "path": "notepad.exe"}},
        null
      ],
      "encoders": [
        {},
        {"left": {"type": "hotkey", "keys": "ctrl+shift+tab"}, "right": {"type": "hotkey", "keys": "ctrl+tab"}}
      ]
    }
  ]
}
```

Ejemplo completo: [`firmware/tools/deck.example.json`](../firmware/tools/deck.example.json).

- **`pages`:** de 1 a 32 páginas. La 0 es la de inicio.
- **`keys`:** hasta 15 teclas, en orden de lectura (fila a fila). `null`, `{}` o que falte = hueco.
  - **`label`:** rótulo, hasta 23 bytes. Si no cabe en la fuente normal, sale en pequeño.
  - **`hint`:** segunda línea pequeña, opcional. No se muestra si hay icono.
  - **`color`:** fondo, `#RRGGBB`. Con icono, es el marco de 3 px.
  - **`icon`:** nombre de `/icons/<icon>.bin`. Si no existe, la tecla sale con color y rótulo.
  - **`action`:** ver abajo. Una tecla con rótulo pero sin acción se dibuja, pero no responde.
- **`encoders`:** opcional; dos objetos con `left`, `right` y `press`, cada uno una acción. Lo que falte
  usa el valor por defecto: el encoder 1 es el volumen (bajar, subir, silencio) y el encoder 2 pasa
  páginas (anterior, siguiente, inicio).

### Acciones

| `type` | Campos | Quién la ejecuta |
|---|---|---|
| `hotkey` | `keys`: `"ctrl+shift+esc"`, `"win+d"`, `"f13"`… | Placa (teclado HID) |
| `media` | `key`: `playpause`, `next`, `prev`, `stop`, `mute`, `volup`, `voldown`, `calculator`, `browser`, `mail`, `mycomputer` | Placa (HID multimedia) |
| `page` | `page`: número, `"next"`, `"prev"` o `"home"` | Placa |
| `mqtt` | `payload`: se publica en `displays/deck/<id>`, sin retain | Placa |
| `launch` | `path` (programa, documento o URL) y `args` opcional (lista) | **App** |
| `text` | `text`: texto a escribir; `\n` es Intro | **App** |

**Nombres de `keys`:**
- **Modificadores:** `ctrl`, `shift` (o `mayus`), `alt` y `win`.
- **Teclas:**
  - Letras `a`-`z` y dígitos `0`-`9`.
  - `f1`-`f24`.
  - `enter`, `esc`, `tab`, `space`, `backspace`, `delete`, `insert`, `home`, `end`, `pgup`, `pgdn`,
    `up`, `down`, `left`, `right`, `prtsc`, `pause`, `capslock`, `menu`.
  - Signos `- = [ ] \ ; ' ` , . /` (también `period`, `comma`, `slash` y `plus`, este último en la
    posición de `=`).
  - Un código HID en hexadecimal, p. ej. `0x2C`.

Las teclas van **por posición física** (teclado US): `ctrl+c` funciona en cualquier distribución, pero los
signos pueden caer en otra tecla del teclado español. Para escribir texto, usa `text`, que lo hace la app
con caracteres Unicode.

## 6. Iconos

`/icons/<nombre>.bin`: **80×80 píxeles en RGB565, byte bajo primero**, sin cabecera (12 800 bytes). Pixel a
pixel, fila a fila, empezando arriba a la izquierda: `((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)`.

La app hace todo el procesado: escalar, centrar, poner las transparencias sobre negro y convertir. La placa
copia los bytes tal cual. Un icono con otro tamaño se ignora.

## 7. Lo que se espera de la app

- **Conexión:** encontrar la placa por VID/PID y página de uso, y **reconectarse sola** cuando la placa se
  reinicia (al grabar firmware, al pulsar RESET). La lectura falla con un error de E/S en ese momento.
- **HELLO cada 2 s** mientras está abierta.
- **Al conectarse:** leer `/deck.json` (FILE_READ) para saber qué hacer con los avisos.
- **`launch`:** `ShellExecute` (en .NET, `Process.Start` con `UseShellExecute = true`) sirve para
  programas, documentos y URLs.
- **`text`:** `SendInput` con `KEYEVENTF_UNICODE`, **un carácter cada vez con una pausa de ~10 ms**. De
  golpe, el Bloc de notas de Windows 11 pierde caracteres. `\n` y `\t` se mandan como las teclas Intro y
  Tab.
- **Guardar la configuración:** primero subir los iconos que falten, después `/deck.json` y luego RELOAD.
  Si RELOAD falla, mostrar el motivo que devuelve la placa.
