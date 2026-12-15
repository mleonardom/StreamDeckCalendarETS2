# Hardware de StreamDeck

## La placa: LCDWIKI ES3C40P

- ESP32-S3 **N16R8**: 16 MB de flash QIO y **8 MB de PSRAM octal**.
- ST7796S 320x480 IPS por SPI. Necesita su propia secuencia de arranque (gamma, inversión): ver
  `firmware/src/core/Display.cpp`.
- Táctil capacitivo **FT6336U** por I²C.
- Codec **ES8311** con amplificador y conector de altavoz (1,25 mm, 2 pines).
- **USB nativo** (GPIO19/20): consola CDC y, más adelante, teclado HID.
- LED RGB WS2812 en GPIO42, ranura microSD (SDIO), cargador de LiPo.

Documentación: <https://www.lcdwiki.com/4.0inch_ESP32-S3_Display>. Esquema:
<https://www.lcdwiki.com/res/ES3C40P/4.0inch_ESP32-S3_Display_Schematic.pdf>.

En el esquema, el bus I²C del táctil, el del conector IIC y el del codec son **el mismo**:
`CTP_SCL / IIC_SCL / AU_SCL`.

## Pines

Solo hay **cuatro GPIO libres** en el conector de expansión: 2, 3, 14 y 21.

| Función | Pin | Nota |
|---|---|---|
| TEMT6000 SIG | GPIO2 | ADC1. Módulo alimentado a **3V3** |
| Botón físico de cambio de pantalla | GPIO14 | Pulsador entre GPIO14 y **GND**. Pull-up interno |
| /INT del PCF8574 | GPIO21 | Cable soldado a la pata 13 del chip. Pull-up interno |
| Libre | GPIO3 | Strapping de JTAG, inocuo |
| I²C SDA / SCL | GPIO16 / GPIO15 | Conector IIC. Compartido con el táctil y el codec |
| Táctil RST / INT | GPIO18 / GPIO17 | En placa |
| I²S MCLK, BCLK, LRCK | 4, 5, 7 | En placa |
| I²S datos ESP32 → códec (altavoz) | **8** | LCDWIKI lo llama `I2S_DI` (nombre desde el códec). Verificado: por el 6 no suena |
| I²S datos códec → ESP32 (micrófono) | 6 | LCDWIKI: `I2S_DO` |
| Amplificador enable | GPIO1 | En placa, **activo bajo** |
| Panel MOSI, MISO, SCLK, CS, DC, BL | 11, 13, 12, 10, 46, 45 | En placa. El reset del panel es el EN |

Direcciones I²C: FT6336U `0x38`, ES8311 `0x18`, HTU21D `0x40`, PCF8574 `0x27` (PCF8574A: `0x3F`).

## Conectores

| Conector | Pines |
|---|---|
| P3 (expansión, 4 pines 1,25 mm) | 1 IO2 · 2 IO3 · 3 IO14 · 4 IO21. **Sin alimentación** |
| P4 (I²C, 4 pines 1,25 mm) | 3V3 y GND (pines 1/2, orden por medir) · 3 SCL · 4 SDA |
| JP3 (2 pines 1,25 mm) | Altavoz, 1,5 W a 8 Ω o 2 W a 4 Ω |

El cableado completo, paso a paso y con sus pruebas, está en [`montaje.md`](montaje.md).
