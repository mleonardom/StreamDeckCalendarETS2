# Manual de montaje — StreamDeck

Cómo cablear y conectar todo lo electrónico, en orden y comprobando cada paso con la placa
encendida. Si una prueba falla, no sigas: lo que añadas después ya no se podrá diagnosticar.

Referencia rápida de pines y direcciones: [`hardware.md`](hardware.md).

---

## 0. Antes de empezar: tres reglas

1. **Todo a 3V3. Nada a 5 V.** Ni el botón, ni el sensor, ni los encoders, ni la mochila del LCD.
   En MultyDeskETS2, un pulsador a 5 V dejó el pin en la zona indeterminada: dio ~1000 pulsaciones
   fantasma por segundo y estropeó semanas de diagnóstico. Además, 5 V en un GPIO del ESP32 lo daña.
2. **Cablea siempre con el USB desconectado.** Conecta para medir o probar y desconecta para volver a tocar.
3. **Mide la tensión con la placa encendida, no la resistencia con la placa apagada.** En MultyDeskETS2,
   los ohmios medidos sobre el circuito montado despistaron. Lo que resolvió la avería fue medir voltios.

---

## 1. Material

| Qué | Cantidad | Nota |
|---|---|---|
| Placa LCDWIKI ES3C40P | 1 | |
| Altavoz de la placa | 1 | Trae su conector de 2 pines 1,25 mm |
| Cable USB-C **de datos** | 1 | Los de solo carga no sirven: el PC tiene que ver la placa como teclado |
| Cables con conector **1,25 mm de 4 pines** | 2 | Para los conectores P3 y P4. Si no vienen con la placa, búscalos como "1.25mm 4 pin" (compatibles con Molex PicoBlade) |
| Sensor de luz TEMT6000 (módulo) | 1 | |
| Pulsador normalmente abierto | 1 | El botón físico de cambio de pantalla |
| HTU21D (módulo) | 1 | El del MultyDeskETS2 sirve |
| Mochila LCD I²C con PCF8574 | 1 | La que tienes |
| Encoder KY-040 | 2 | |
| Trozo de placa perforada o regleta | 1 | Para repartir 3V3, GND y el bus I²C (sección 3) |
| Cable fino tipo wire-wrap (30 AWG) | un poco | Para el /INT del PCF8574 |
| Termorretráctil, cables dupont | | |

Herramientas: soldador de punta fina, estaño, **malla o bomba desoldadora** (para separar la LCD de
la mochila), **multímetro**, pelacables y lupa para la soldadura del /INT.

---

## 2. Los conectores de la placa

Están en la parte trasera. Los que se usan:

| Conector | Qué es | Pines |
|---|---|---|
| **P3** (4 pines, 1,25 mm) | GPIO de expansión | 1 = **IO2** · 2 = **IO3** · 3 = **IO14** · 4 = **IO21** |
| **P4** (4 pines, 1,25 mm) | I²C | **3V3**, **GND**, 3 = **SCL** (IO15) · 4 = **SDA** (IO16) |
| **JP3** (2 pines, 1,25 mm) | Altavoz | SP+ / SP− |
| **USB-C** | Alimentación, programación y teclado USB | |

> **P3 no tiene alimentación ni masa.** Solo lleva los cuatro GPIO. Los **únicos** 3V3 y GND disponibles
> para tus módulos están en **P4**. Por eso hace falta la placa de reparto de la sección 3.

> **El orden de 3V3 y GND en los pines 1 y 2 de P4 no está claro en el esquema.** Se comprueba con el
> multímetro en el paso 4.2, **antes** de conectar nada. No te fíes del color de los cables: los de
> 1,25 mm no siguen ningún convenio.

Sobre P3, el GPIO3 (pin 2) queda libre: no lo conectes.

---

## 3. El esquema completo

```
                         ES3C40P
     ┌─────────────────────────────────────────────┐
     │  P4 (I2C)                   P3 (expansion)  │
     │  3V3 GND SCL SDA            IO2 IO3 IO14 IO21│
     └───┬───┬───┬───┬──────────────┬───────┬───┬──┘
         │   │   │   │              │  (no) │   │
   ┌─────┴───┴───┴───┴──────┐       │       │   │
   │   PLACA DE REPARTO     │       │       │   │
   │  ════ 3V3 ═══════════  │       │       │   │
   │  ════ GND ═══════════  │       │       │   │
   │  ════ SCL ═══════════  │       │       │   │
   │  ════ SDA ═══════════  │       │       │   │
   └──┬──────┬──────┬───────┘       │       │   │
      │      │      │               │       │   │
   HTU21D  Mochila TEMT6000 ◄── SIG ┘       │   │
  (4 hilos) PCF8574 (VCC,GND)               │   │
           (4 hilos)                        │   │
            │  /INT (pata 13) ──────────────┼───┘
            │                               │
     KY-040 #1 y #2           Pulsador: IO14 ─┤├─ GND
     (por su conector de 16 pines)
```

En la placa de reparto, cuatro pistas: **3V3**, **GND**, **SCL** y **SDA**. De ellas salen:

| Módulo | 3V3 | GND | SCL | SDA | Señal a P3 |
|---|---|---|---|---|---|
| HTU21D | VIN / VCC | GND | SCL | SDA | — |
| Mochila PCF8574 | VCC | GND | SCL | SDA | /INT → **IO21** (P3-4) |
| TEMT6000 | VCC | GND | — | — | SIG / OUT → **IO2** (P3-1) |
| Pulsador | — | un contacto | — | — | el otro contacto → **IO14** (P3-3) |

Los encoders toman 3V3 y GND de la propia mochila (sección 5.4), no de la placa de reparto.

**Consumo:** todo junto son unos pocos mA. El regulador de 3V3 de la placa da 800 mA. Sobra.

**Resistencias de pull-up del I²C:** la placa ya lleva las suyas, y la mochila y el HTU21D traen
otras. En paralelo quedan en torno a 2 kΩ, que va bien a 3V3 y 400 kHz. **No añadas más.**

---

## 4. Montaje paso a paso

### 4.1 La placa sola, con el altavoz

1. Conecta el altavoz a **JP3**. El manual de LCDWIKI pide que el conector entre **en vertical**, sin forzarlo de lado.
2. Conecta el USB-C al PC y graba el firmware:
   ```
   cd d:\Projects\StreamDeck\firmware
   pio run -e sd-dev -t upload
   pio device monitor
   ```
   Si la subida no encuentra el puerto: mantén **BOOT**, pulsa **RESET** y suelta BOOT.
3. **Comprueba en el log:**
   - `PSRAM SI, 8388608 B | flash 16 MB`
   - El escaneo I²C muestra `0x38 FT6336U (tactil)` y `0x18 ES8311 (codec)`.
   - `[touch] FT6336U listo`
4. **Comprueba en la pantalla:**
   - Sale el calendario **sin espejo**: los textos se leen bien y no están invertidos de izquierda a derecha.
   - Los colores son correctos: el fondo no aparece en negativo.
   - Manda `t` por el monitor y toca las cuatro esquinas. Arriba a la izquierda debe dar cerca de `0,0` y abajo a la derecha, cerca de `479,319`.

Si algo de esto falla, **para aquí y pásame el log**. Se corrige en el firmware, no en el cableado.

### 4.2 Medir P4: ¿dónde están 3V3 y GND?

Con la placa encendida por USB y el cable de 4 pines enchufado en **P4**, sin nada al otro extremo:

1. Multímetro en voltios DC.
2. Mide entre los hilos de los pines 1 y 2. Uno de los dos órdenes da **+3,3 V**: la punta roja está en **3V3** y la negra en **GND**.
3. **Marca los dos hilos** con cinta o termorretráctil de color: rojo para 3V3 y negro para GND.
4. Desconecta el USB.

### 4.3 La placa de reparto + HTU21D

1. En la placa perforada, haz cuatro pistas: 3V3, GND, SCL y SDA.
2. Suelda los cuatro hilos del cable de P4 a sus pistas, con 3V3 y GND según lo que mediste.
3. Conecta el HTU21D: VIN a 3V3, GND a GND, SCL a SCL y SDA a SDA.
4. **Prueba:** USB conectado y orden `i` por el monitor → debe aparecer `0x40 HTU21D`, además de `0x38` y `0x18`.
   Si desaparece `0x38`, has cruzado SDA y SCL o hay un corto que tumba todo el bus, el táctil incluido.
   Desconecta y revisa.

### 4.4 El botón físico

1. Suelda un hilo a cada contacto del pulsador.
2. Uno va a la pista **GND** de la placa de reparto.
3. El otro va al **pin 3 de P3 (IO14)**.
4. **No lleva resistencia**: el firmware activa el pull-up interno del ESP32. **No lo conectes a 3V3 ni a 5 V.**
5. **Prueba:** al arrancar, el log dice `[boton] GPIO14 con pull-up, reposo ALTO (ahora suelto)`.
   Una pulsación corta cambia de pantalla: Calendario → Tablero → Deck. Si cambia **sola**, para:
   no debería pasar con el pull-up interno, y significa que algo está mal cableado.

### 4.5 El sensor de luz TEMT6000

1. VCC a la pista **3V3**. **No a 5 V**: a 5 V, su salida supera los 3,3 V a plena luz y el pin del ESP32 no la aguanta.
2. GND a la pista **GND**.
3. SIG (u OUT) al **pin 1 de P3 (IO2)**.
4. Colócalo donde vea la luz de la habitación, no la de la propia pantalla.
5. **Prueba:** manda `l` por el monitor. Tápalo con el dedo y luego apúntale con una linterna: los mV tienen que bajar casi a cero y subir a cientos o miles.
   **Apunta los mV que salen con tu luz normal de día, de noche con lámpara y a oscuras.** Con eso ajusto
   los umbrales del brillo y del tema.

### 4.6 La mochila PCF8574 (sin encoders todavía)

**a) Separar la LCD.** Si la mochila está soldada a una LCD, desuelda los 16 pines con malla o bomba.
Si no te importa perder la LCD, también vale cortar los pines al ras de la LCD y luego limpiar los
restos de la mochila.

**b) Quitar el jumper del backlight** (el puente de 2 pines del borde de la mochila). Así se aísla el
transistor que cuelga de P3.

**c) Identificar el chip.** Lee la serigrafía con lupa:
- `PCF8574T` → dirección **0x27** con los tres puentes A0, A1 y A2 sin soldar.
- `PCF8574AT` → dirección **0x3F** con los puentes sin soldar.
  **Nunca sueldes los tres puentes A0-A2 en un "A"**: daría 0x38, la misma dirección que el táctil, y el táctil dejaría de funcionar.

**d) Soldar el /INT.** La mochila no saca la señal de interrupción, así que hay que tomarla del chip:

```
          PCF8574(A)T  (SOIC-16, vista desde arriba)
               ┌───╮_╭───┐
         A0  1 │ •       │ 16  VDD
         A1  2 │         │ 15  SDA
         A2  3 │         │ 14  SCL
         P0  4 │         │ 13  /INT   ◄── aquí
         P1  5 │         │ 12  P7
         P2  6 │         │ 11  P6
         P3  7 │         │ 10  P5
        VSS  8 │         │  9  P4
               └─────────┘
```

- La pata 1 está junto al punto o la muesca del chip. La 13 es la **cuarta empezando por arriba en el lado derecho**, entre P7 (12) y SCL (14).
- Usa hilo de 30 AWG. Estaña primero la punta del hilo, apóyala sobre la pata y toca un instante con el soldador. Sin apenas estaño nuevo.
- **Comprueba con el multímetro en continuidad** que la pata 13 **no** hace puente con la 12 ni con la 14.
- Fija el hilo a la placa con una gota de cola caliente para que un tirón no arranque la pata.
- El otro extremo va al **pin 4 de P3 (IO21)**.

**e) Alimentación y bus.** Los pines de la mochila son **GND, VCC, SDA y SCL**. Conéctalos a las pistas
de la placa de reparto, con VCC a **3V3**.

**f) Prueba:** orden `i` → debe aparecer `0x27` (o `0x3F`) además de los anteriores.

### 4.7 Los encoders KY-040

Cada KY-040 tiene 5 pines: `CLK`, `DT`, `SW`, `+` y `GND`. Van al **conector de 16 pines** donde
estaba la LCD:

```
 Conector de 16 pines de la mochila (numerado como en la LCD)

  1   2   3   4   5   6   7   8   9  10  11  12  13  14  15  16
 GND VCC  V0  RS  RW  E   D0  D1  D2  D3  D4  D5  D6  D7  A   K
  │   │       P0  P1  P2  ── sin uso ──  P4  P5  P6  P7
  │   │        │   │   │                  │   │   │
  │   │      CLK  DT  SW                 CLK  DT  SW
  │   │      └─ encoder 1 ─┘             └─ encoder 2 ─┘
  │   └── "+" de los dos encoders (es 3V3: la mochila va a 3V3)
  └────── GND de los dos encoders
```

| Pin del conector | Señal | Encoder |
|---|---|---|
| 1 | GND | GND de los dos |
| 2 | VCC (3V3) | `+` de los dos |
| 4 | P0 | Encoder 1 **CLK** |
| 5 | P1 | Encoder 1 **DT** |
| 6 | P2 | Encoder 1 **SW** |
| 11 | P4 | Encoder 2 **CLK** |
| 12 | P5 | Encoder 2 **DT** |
| 13 | P6 | Encoder 2 **SW** |
| 14 | P7 | Libre |

> **Montaje final (16-dic-2026):** al soldarlos en la carcasa los encoders quedaron cruzados: el que hace de
> **encoder 1** (volumen) está en P4-P6 y el **encoder 2** en P0-P2. El firmware ya lo tiene en cuenta
> (`kPins` en `firmware/src/hw/Encoders.cpp`); la tabla de arriba es el cableado original del protoboard.
| 3, 7–10, 15, 16 | — | **No conectar** (V0 es el potenciómetro de contraste; 15 y 16 son el backlight y P3) |

Notas:
- Comprueba con el multímetro que el pin 2 del conector da **3,3 V** con la placa encendida. Si da 5 V, la mochila no está alimentada desde 3V3: para y revisa el paso 4.6e.
- El `+` del KY-040 alimenta sus resistencias de pull-up de CLK y DT. Por eso tiene que ser 3V3.
- **Prueba:** con el firmware actual (fase 2), los encoders **todavía no hacen nada**. Su driver llega en la fase 5.
  De momento basta con que `i` siga mostrando todo el bus igual que antes. Si al conectarlos desaparece algo, revisa
  que no hayas puesto un encoder en los pines 15/16.

---

## 5. Comprobación final

Con todo conectado y la orden `i`:

```
[i2c] 0x18  ES8311 (codec)
[i2c] 0x27  PCF8574 (mochila LCD)     <- o 0x3F
[i2c] 0x38  FT6336U (tactil)
[i2c] 0x40  HTU21D
[i2c] 4 dispositivo(s) en el bus
```

Además:
- [ ] El botón cambia de pantalla y no hay pulsaciones fantasma en reposo.
- [ ] `l` responde a la luz, y el brillo de la pantalla sube y baja solo en unos segundos.
- [ ] El calendario muestra temperatura y humedad del HTU21D.
- [ ] El táctil responde en las tres pantallas.

---

## 6. Qué me tienes que pasar

1. El log completo del arranque (desde `StreamDeck` hasta el primer pintado).
2. Si la imagen o el táctil salieron espejados, y en qué sentido.
3. Los mV del TEMT6000 en tres condiciones: luz de día, de noche con la lámpara y a oscuras.
4. Qué chip lleva la mochila (`PCF8574T` o `PCF8574AT`) y la dirección que sale en el escaneo.
5. Si soldaste el /INT.

Con eso cierro las fases 0-2 y sigo con el teclado USB y el Deck.
