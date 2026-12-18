# StreamDeck — firmware

Firmware de **tres pantallas** para la **LCDWIKI ES3C40P** (ESP32-S3 N16R8, ST7796S 320x480 IPS
en rotación 3 → **480x320 apaisado**, táctil capacitivo FT6336U):

1. **Calendario**: calendario, reloj, clima (HTU21D) y escenas de openHAB.
2. **Tablero ETS2**: el cuadro de mandos de Euro Truck Simulator 2.
3. **Stream Deck**: botonera configurable desde una app de Windows.

Parte de [`MultyDeskETS2`](../../MultyDeskETS2). Su README sigue siendo la referencia del calendario,
las escenas y el tablero, que aquí se mantienen sin cambios. Este documento solo recoge lo que
cambia. El cableado está en [`../docs/hardware.md`](../docs/hardware.md).

## Estado

| Fase | Qué | Estado |
|---|---|---|
| 0 | Arranque de la placa: panel, PSRAM, I²C, táctil | **Verificado en la placa** |
| 1 | Calendario + ETS2 portados, ModeManager de 3 pantallas, Deck vacía | **Verificado en la placa** (botón físico incluido) |
| 2 | TEMT6000 + brillo continuo | **Verificado y calibrado en la placa** |
| 3 | USB compuesto (HID) + Deck con acciones locales | **Verificado en la placa** |
| 4 | Audio (ES8311 + altavoz) | **Verificado en la placa** |
| 5 | Encoders KY-040 con el PCF8574 | **Verificado en la placa** |
| 6 | Protocolo USB con la app + LittleFS (configuración e iconos) | **Verificado en la placa** con `tools/deckctl.py` |
| 7 | App de Windows (C# / WPF, en [`app/`](../app/README.md)): bandeja + editor visual | **Verificado en la placa** |

## Cambiar de pantalla

Lo decide [`src/ui/ModeManager.cpp`](src/ui/ModeManager.cpp):

| Situación | Resultado |
|---|---|
| El juego arranca | Al tablero **sin retardo**, desde cualquier pantalla (incluido el deck) |
| El juego se pausa | Sigue en el tablero |
| ETS2 cerrado o servidor caído durante 60 s | Vuelve a la pantalla **de la que vino**: calendario o deck |
| **Botón físico, pulsación corta** | Calendario → Tablero → Deck → … Congela el automatismo hasta que el enlace cambie de verdad. **Sin servidor de ETS2 (o sin WiFi) se salta el tablero** |
| **Botón físico, pulsación larga** (2 s) | Abre **Ajustes** (brillo y volumen) encima de la pantalla actual. Ir a hoy, página siguiente del tablero o inicio de la Deck se hacen con los encoders |
| Botón con Ajustes abierta (corta o larga) | Vuelve a la pantalla de antes |
| Botón mantenido al arrancar | Portal de WiFiManager |

El botón es un **pulsador físico** en GPIO14. En la pantalla no hay ningún control táctil para cambiar de pantalla.

## Stream Deck

Windows ve la placa como **DeskScreen02**, un dispositivo compuesto: puerto COM (`Serial`), teclado HID,
control multimedia HID ([`src/usb/UsbHid.cpp`](src/usb/UsbHid.cpp)) y un **HID vendor** para la app
([`src/usb/HostLink.cpp`](src/usb/HostLink.cpp)). Las teclas funcionan sin driver ni app. Van por **código de
uso HID** (posición física), así que no dependen de la distribución del teclado.

**Configuración:** `/deck.json` en LittleFS, de 1 a 32 páginas de 15 teclas con rótulo, color, icono y acción, y
lo que hacen los encoders en cada página. Si el archivo no existe, se usa la embebida
([`src/deck/DeckDefault.h`](src/deck/DeckDefault.h)), que tiene el mismo formato. Un JSON que no vale se rechaza
y la Deck sigue con la configuración anterior. **Iconos:** `/icons/<nombre>.bin`, 80×80 RGB565, cacheados en
PSRAM.

**Acciones:**
- **Las ejecuta la placa:** `hotkey`, `media`, `page` y `mqtt`. `mqtt` publica en `displays/deck/02`, sin
  retain.
- **Las ejecuta la app:** `launch` (programas, documentos o URLs) y `text`. La placa le manda un aviso con la
  página y la tecla. Sin la app conectada, esas teclas suenan a error.

**Franja inferior:**
- **Izquierda:** nombre de la página y un punto por página. Si los puntos no caben tras el nombre, pone «3/20».
- **Centro:** la **hora** (HH:MM, en 12 o 24 h según el ajuste del calendario), para verla de un vistazo
  también desde la Deck.
- **Derecha:** dos etiquetas, **USB** (teclado enumerado) y **APP** (app conectada).

El contrato con la app (órdenes, `deck.json`, iconos) está en
[`docs/protocolo-usb.md`](../docs/protocolo-usb.md).

### `tools/deckctl.py`: app mínima

La app de verdad es la de [`app/`](../app/README.md). `deckctl.py` queda para pruebas y scripts desde la
línea de órdenes, y puede usarse con la app abierta. Requiere `pip install hidapi pillow`.

```
python tools/deckctl.py info                          # nombre, páginas, espacio libre
python tools/deckctl.py push-config tools/deck.example.json
python tools/deckctl.py get-config [salida.json]
python tools/deckctl.py icon notepad imagen.png --reload
python tools/deckctl.py ls /icons
python tools/deckctl.py listen --run                  # ejecuta launch/text al pulsarlas
```

[`tools/deck.example.json`](tools/deck.example.json) es la configuración de prueba más una página "PC" con
`launch`, `text`, un icono y encoders propios.

## Encoders

Dos KY-040 a través del PCF8574 de una mochila de LCD (`0x27`), con su /INT soldado al GPIO21
([`src/hw/Encoders.cpp`](src/hw/Encoders.cpp)). Una tarea atiende la interrupción, lee el puerto bajo el mutex del
bus y decodifica la cuadratura con una tabla: un paso por clic. También lee cada 20 ms aunque no llegue la
interrupción, como respaldo.

| Encoder | Girar | Pulsar |
|---|---|---|
| 1 (P4-P6) | Volumen del PC | Silencio |
| 2 (P0-P2) | Calendario: mes · Tablero: página · Deck: página | Calendario: hoy · Deck: página inicial |

Al montarlos en la carcasa quedaron cruzados respecto al protoboard: el encoder 1 está en P4-P6 y el 2 en
P0-P2. Se corrigió en `kPins` de [`src/hw/Encoders.cpp`](src/hw/Encoders.cpp), no en el cableado.

En la Deck hacen lo que diga cada página de `deck.json` (por defecto, lo de la tabla); en las demás pantallas, siempre lo de la tabla.
Verificado: 140 pasos sin pérdidas a giro lento y rápido, y /INT funcionando.

## Sonido

Altavoz en JP3: códec ES8311 (I²C `0x18`) + amplificador FM8002E ([`src/hw/Audio.cpp`](src/hw/Audio.cpp)).
Los sonidos se **sintetizan** al vuelo (tonos con envolvente a 16 kHz), sin archivos:

| Sonido | Cuándo |
|---|---|
| Clic | Tecla de la Deck o botón de escena |
| Blip de dos notas | Cambio de pantalla con el botón físico |
| Aviso de tres tonos | Vence el temporizador de una escena |

- **Datos I²S por el GPIO8**, no por el 6: la tabla de LCDWIKI nombra los pines desde el códec.
- **Arranque del amplificador:** tarda en arrancar, y con 20 ms se perdía el primer clic. Ahora se esperan 150 ms
  al encenderlo y se mantiene encendido 60 s tras el último sonido.
- **Volumen:** en `Settings` (NVS), por defecto 50 %. Se aplica en el DAC del códec: 100 % = 0 dB, 1 % = −40 dB.
  En la placa se dejó al 100 %.

## Brillo automático

El TEMT6000 da una tensión proporcional a la luz (~5 mV/lux). [`src/hw/LightSensor.cpp`](src/hw/LightSensor.cpp)
la suaviza (~2 s) y la pasa a una escala **logarítmica** de 0 a 1. Con ese valor, el brillo se interpola entre
`brightnessMin` (25 %) y `brightnessMax` (100 %). La barra de AUTO en Ajustes mueve también ese mínimo, 2,5 puntos
por paso: de 5 % (abajo) a 65 % (arriba). Sin esto, con el cuarto a oscuras el sensor está en su suelo y la barra
no cambiaba nada. Los porcentajes son **brillo percibido**:
`Backlight` los eleva al cuadrado antes del PWM; con PWM lineal el cambio apenas se notaba. El tema automático
usa la misma lectura, con dos umbrales (oscuro por debajo de 130 mV, claro por encima de 180 mV) y 4 s de
permanencia.

**Calibrado el 15-dic-2026** con el sensor arriba y mirando al frente, en su posición final: lámpara ~330 mV,
penumbra ~88 mV, tapado ~50 mV. Ese es el suelo del ADC del S3, que nunca da 0. Por debajo de 50 mV el brillo
ya va al mínimo. La orden `l` imprime la lectura.

### Ajustes: brillo y volumen a mano

La pantalla de Ajustes ([`src/ui/SettingsScreen.cpp`](src/ui/SettingsScreen.cpp)) se abre manteniendo el
botón 2 s. Tiene dos deslizadores, que se mueven con el dedo o con los encoders: el 1 el brillo (en
MANUAL de 5 en 5; en AUTO, un cuarto de octava de sensibilidad por paso) y el 2 el volumen, de 5 en 5.

- **Brillo, dos modos** con el selector **AUTO | MANUAL**. Cada modo recuerda su valor:
  - **MANUAL:** el deslizador es el brillo (5-100 %) y el sensor no lo toca (`brightnessManual` y
    `brightnessManualPct`). Hace falta cuando la luz del puesto no llega al sensor. Medido el 16-dic-2026:
    dentro de la carcasa, con la luz del techo, leía 45-52 mV, lo mismo que tapado, y ninguna ganancia
    saca señal del ruido.
  - El **tema** no depende de este modo: se elige con su botón (automático, claro u oscuro). Si el sensor
    no ve luz, el automático se queda en oscuro.
- **AUTO = sensibilidad del sensor:**
  - Dentro de la carcasa al TEMT6000 le llega menos luz, y el automático cree que es más de noche: el brillo
    se queda bajo y el tema oscuro entra antes.
  - El deslizador multiplica la luz medida **por encima del suelo del ADC** (×0,25 a ×16, en cuartos de
    octava; `lightGain` en NVS). Con el sensor tapado sigue siendo oscuro.
  - Mueve a la vez el brillo y el umbral del tema, y los dos siguen siendo automáticos.
  - El chip **x1** (y la marca en la pista) vuelve al valor de fábrica.
  - La orden `l` muestra la lectura cruda y la compensada.
- **Volumen** del altavoz de la placa, de 0 a 100. Al soltar suena un clic de prueba.

La configuración en NVS está en la versión 5. Las versiones 2 a 4 se migran sin perder nada.

## Compilar y grabar

```
pio run -e streamdeck  -t upload    # produccion
pio run -e sd-dev      -t upload    # + captura y ordenes por serie
pio run -e sd-perf     -t upload    # + tiempos de http/json y heap
pio run -e sd-offline  -t upload    # sin red ni juego: estado sembrado
```

USB nativo en modo TinyUSB: `Serial` es un CDC. **Se graba sin BOOT**: la subida abre el puerto a 1200
baudios, el core reinicia en modo descarga y, al acabar, la placa arranca sola. Si el firmware que tiene la
placa está colgado o es de `sd-diag`, conéctala con **BOOT** pulsado (sale como otro COM).

`sd-diag` usa USB-Serial-JTAG, que **no tiene HID** (la Deck solo escribe en el log) y en Windows siempre
pide BOOT para grabar. Úsalo solo para depurar arranques.

Órdenes por serie en `-dev`/`-offline`:

| Orden | Qué hace |
|---|---|
| `S` | Volcado de pantalla (`tools/screenshot.py`) |
| `T` | Patrón de color |
| `m` | Pantalla siguiente, igual que el botón |
| `n` / `p` | Página siguiente / anterior del tablero |
| `d` | Volcado de la telemetría |
| `r` | Activa o desactiva la traza del táctil (coordenadas crudas y convertidas) |
| `l` | Lectura del TEMT6000 y brillo objetivo |
| `i` | Escaneo del bus I²C |
| `x` | Volcado crudo de los registros del táctil durante 6 s |
| `g` | Alterna la gamma del panel (TFT_eSPI / LCDWIKI) |
| `a` | Escala de prueba por el altavoz |
| `A` | Estado del audio y volcado de registros del ES8311 |
| `v` | Volumen 0 → 25 → 50 → 75 → 100 % (se guarda) |
| `o` | Diagnóstico: alterna el pin de datos I²S entre 8 y 6 |
| `e` | Estado de los encoders: puerto, /INT, interrupciones y posiciones |

## Lo que cambia respecto a MultyDeskETS2

- **PSRAM de 8 MB.** El sprite compartido sigue en **SRAM interna** a propósito: el render de glifos
  escribe píxel a píxel y la PSRAM es más lenta. Crece a 352x96 para que una tecla del deck quepa de una vez.
- **Un solo bus I²C** (GPIO16/15) para el táctil, el codec, el HTU21D y el expansor, **con mutex**
  ([`src/hw/I2cBus.h`](src/hw/I2cBus.h)). El HTU21D espera sus conversiones fuera del lock.
- **Táctil capacitivo**: ya no hay calibración. La interfaz de `touch::poll()` no cambia.
- **Secuencia de arranque del panel** de LCDWIKI (gamma e inversión del IPS), enviada desde
  [`src/core/Display.cpp`](src/core/Display.cpp) tras `tft.init()`, sin tocar `lib/TFT_eSPI`.
- **Mismo dispositivo `02`** que MultyDeskETS2, porque lo reemplaza: openHAB no cambia (escenas en
  `displays/confs/scenes/02`). **No encender los dos a la vez**: pelearían por el mismo clientId de MQTT.
- **Particiones de 16 MB**: dos ranuras de app de 4 MB y LittleFS de ~7,9 MB para la configuración del deck.
  Las fuentes siguen en PROGMEM.

## Arranque en la placa (fase 0) — verificado el 15-dic-2026

- PSRAM de 8 MB y flash de 16 MB detectadas; el escaneo I²C ve el táctil (`0x38`) y el codec (`0x18`).
- Imagen sin espejo y con colores correctos. **Rotación 1**: el USB-C queda a la derecha.
- Táctil orientado: las flechas del calendario responden donde se tocan. Junto al borde, el FT6336U da
  coordenadas unos píxeles hacia fuera: el botón de tema tiene 10 px de margen de toque (`Widget::setHitPad`).
- WiFi, MQTT, festivos y escenas llegan como en MultyDeskETS2.

Dos fallos daban el mismo síntoma (el USB conecta y desconecta sin parar; en un USB 3 ni enumera) y
**no eran de cableado**:

1. **La flash es de Zbit (`0x5E`) y no arranca en QIO.** El proyecto usa `dio_opi` / `dio`.
2. **TFT_eSPI reiniciaba el chip en `tft.init()`**: en el S3 con el core 2.0.17 hace falta `-DUSE_FSPI_PORT`
   (ver `platformio.ini`).

Para diagnosticar un arranque que se cuelga: entorno `sd-diag` (USB-Serial-JTAG, que no se cae con el
programa, y marcas `[boot] >>` antes de cada etapa) más `python tools/listen.py auto 60`.

Arreglado después del arranque:
- **Gamma del panel:** la de LCDWIKI oscurecía los grises medios (#C8D0D0 se veía como #707070). Se usa la de
  TFT_eSPI, elegida mirando el panel. La orden `g` alterna las dos en caliente.
- **Sprite en SRAM interna:** `setAttribute(PSRAM_ENABLE, false)` no bastaba, porque el core manda a PSRAM
  cualquier `malloc` de más de 4 KB. Se sube el umbral (`heap_caps_malloc_extmem_enable`) mientras se crea.
- **Error 31 de COM4:** lo provocaba el toque a 1200 baudios de la subida: `use_1200bps_touch = no` se lee
  como la cadena "no", que es verdadera. En `sd-diag` va vacío.

Pendiente:
- Grabar `sd-diag` pide **BOOT al conectar**: en Windows el DTR/RTS del USB-Serial-JTAG no reinicia el chip,
  y forzar el modo descarga desde el firmware deja la placa fuera del USB. Los demás entornos (TinyUSB) se
  graban sin BOOT, comprobado en la fase 3.
- Si el volcado de pantalla falsea el color en este panel, como pasaba en el FNK0103-S.
