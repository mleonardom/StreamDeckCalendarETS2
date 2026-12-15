// Dibujo de regiones mas altas que la banda del sprite compartido.
//
// El sprite mide 352x72 (Canvas.h). Una region mas alta se entrega en varias
// pasadas: se abre una banda, se dibuja TODO el contenido con la y desplazada
// hacia arriba, y el sprite recorta lo que se sale. Funciona incluso con
// coordenadas negativas porque drawPixel/drawFastHLine/fillRect del sprite
// hacen comprobacion de rango y descartan (Sprite.cpp:1638), y los glifos
// suavizados se dibujan exactamente con esas primitivas
// (Smooth_font.cpp:461-520).
#pragma once

#include <Arduino.h>

#include "core/Canvas.h"

// `draw` recibe el sprite y el desplazamiento `dy` que debe sumar a todas sus
// coordenadas verticales.
template <typename F>
void bandedRegion(Canvas& c, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t bg, F&& draw) {
  const int16_t band = c.bandHeight();
  if (band <= 0) return;
  for (int16_t off = 0; off < h; off += band) {
    const int16_t bh = min<int16_t>(band, int16_t(h - off));
    TFT_eSprite& g = c.open(x, int16_t(y + off), w, bh, bg);
    draw(g, int16_t(-off));
    c.commit();
  }
}
