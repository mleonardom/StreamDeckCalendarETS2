// Piezas de dibujo reutilizables por las tres paginas.
//
// Todas reciben un sprite YA ABIERTO por Canvas y coordenadas LOCALES a la
// region. Asi una misma pieza sirve dentro de una region normal o dentro de una
// banda (basta con desplazar la y que se le pasa: el sprite recorta lo que se
// sale, incluidas las coordenadas negativas -- ver Sprite.cpp:1638).
//
// Trampa a respetar: nunca dibujar texto con x local exactamente 0. En
// Smooth_font.cpp:405 hay un `if (cursor_x == 0) cursor_x -= gdX[gNum];` que
// desplaza el glifo por su bearing izquierdo. Siempre padding >= 1.
#pragma once

#include <Arduino.h>
#include <TFT_eSPI.h>

#include "core/Fonts.h"

namespace paint {

// Testigos del salpicadero. Se dibujan con primitivas en vez de bitmaps: el
// color se decide en tiempo de ejecucion sin duplicar assets, no cuestan flash
// y no hace falta una herramienta de conversion.
enum class TellTale : uint8_t {
  BlinkLeft,
  LowBeam,
  HighBeam,
  Beacon,
  AirPressure,
  BrakeLights,
  ParkBrake,
  FuelWarn,
  Cruise,
  BlinkRight,
};

// Dibuja el testigo centrado en (cx, cy) dentro de una caja de 32x32.
void tellTale(TFT_eSprite& g, int16_t cx, int16_t cy, TellTale id, uint16_t color, uint16_t bg);

// Barra segmentada horizontal. `pct` 0..100. Los segmentos por encima de
// `redlinePct` se pintan en `redline` cuando estan encendidos.
void barGauge(TFT_eSprite& g, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t pct,
              uint16_t on, uint16_t off, uint16_t bg, uint8_t redlinePct = 101,
              uint16_t redline = 0);

// Arco segmentado de velocidad. (cx, cy) en coordenadas locales; el llamante
// las desplaza para dibujar por bandas. `filled` es el numero de segmentos
// encendidos; el ultimo se pinta con `head` y hace de aguja.
void segmentedArc(TFT_eSprite& g, int16_t cx, int16_t cy, int16_t rOuter, int16_t rInner,
                  int16_t segments, int16_t filled, int16_t startDeg, int16_t spanDeg,
                  uint16_t on, uint16_t off, uint16_t head, uint16_t bg);

// Fila de "etiqueta ....... VALOR unidad" con reparto MEDIDO, no con offsets
// fijos. Pinta primero la unidad y el valor pegados a la derecha, mide lo que
// sobra y elige `longLabel` o, si no cabe, `shortLabel`. Sin esto las etiquetas
// largas ("AUTONOMIA", "CRUCERO") se comen el valor en cuanto la caja es
// estrecha o la fuente cambia de tamano.
void valueRow(TFT_eSprite& g, int16_t x, int16_t y, int16_t w, int16_t h, const char* longLabel,
              const char* shortLabel, const char* value, const char* unit, const FontDef& valueFont,
              uint16_t valueColor, uint16_t labelColor, uint16_t bg);

// Pastilla: una valueRow sobre un rectangulo redondeado.
void pill(TFT_eSprite& g, int16_t x, int16_t y, int16_t w, int16_t h, const char* longLabel,
          const char* shortLabel, const char* value, uint16_t accent, uint16_t bg);

// Caja de marcha: recuadro con la letra o el numero centrado.
void gearBox(TFT_eSprite& g, int16_t x, int16_t y, int16_t w, int16_t h, const char* gear,
             const FontDef& font, uint16_t accent, uint16_t bg);

// Senal circular de limite de velocidad, estilo senal de trafico. `ringColor`
// cambia a rojo (y parpadea) cuando hay exceso.
void speedSign(TFT_eSprite& g, int16_t cx, int16_t cy, int16_t r, int16_t ring, const char* value,
               uint16_t ringColor, uint16_t face, uint16_t textColor, uint16_t bg);

// Etiqueta pequena en mayusculas sobre fondo transparente.
void label(TFT_eSprite& g, int16_t x, int16_t y, const char* text, uint16_t color, uint16_t bg,
           uint8_t datum = TL_DATUM);

}  // namespace paint
