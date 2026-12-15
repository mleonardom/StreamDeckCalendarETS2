// Renderizador por regiones sobre un unico sprite compartido.
//
// Por que existe: en TFT_eSPI.h:438-445, drawPixel/drawLine/drawFastVLine/
// drawFastHLine/fillRect son virtuales y TFT_eSprite los sobreescribe. Al
// dibujar dentro de un sprite, cada pixel antialiaseado de un glifo (y cada
// esquina de fillSmoothRoundRect) pasa de ser una transaccion SPI completa
// -- mutex + CASET + PASET + RAMWR para entregar 2 bytes -- a una escritura a
// RAM, y la region entera se entrega al panel con un solo blit. Eso, mas las
// fuentes en flash, es lo que convierte los 181 ms de dibujar una palabra en
// unos pocos milisegundos.
//
// Uso:
//     auto& g = canvas.open(x, y, w, h, bgColor);
//     canvas.setFont(fonts::Body16);
//     g.drawString("hola", w / 2, h / 2);   // coordenadas LOCALES a la region
//     canvas.commit();
#pragma once

#include <TFT_eSPI.h>

#include "core/Fonts.h"

class Canvas {
 public:
  // 352x96 @16bpp = 67.584 B. Cubre de una sola pasada la region mas ancha que
  // se dibuja junta (el popup, 350 px) y la mas alta (una tecla del deck,
  // 86 px). En MultyDeskETS2 era 352x72; el S3 tiene bastante mas SRAM interna
  // libre. Va en SRAM interna y no en PSRAM a proposito: el render de glifos
  // escribe pixel a pixel y la PSRAM es varias veces mas lenta para eso.
  static constexpr int16_t kPreferredW = 352;
  static constexpr int16_t kPreferredH = 96;

  bool begin();
  bool ready() const { return _ready; }

  // Alto util de banda. Las regiones mas altas que esto deben dibujarse por
  // bandas (lo hace CalendarWidget con las filas de semanas).
  int16_t bandHeight() const { return _h; }
  int16_t bandWidth() const { return _w; }

  // Abre una region. Rellena solo el sub-rect con bg y devuelve el sprite listo
  // para dibujar en coordenadas locales (0,0 = esquina de la region).
  TFT_eSprite& open(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t bg);

  // Entrega la region abierta al panel.
  void commit();

  // Carga la fuente solo si no es ya la activa. El estado de fuente vive en el
  // objeto sprite, asi que persiste entre regiones.
  void setFont(const FontDef& font);
  const FontDef* activeFont() const { return _font; }

  TFT_eSprite& spr() { return *_spr; }

  size_t bufferBytes() const { return size_t(_w) * size_t(_h) * 2; }

 private:
  // Puntero, no valor: TFT_eSprite no es asignable (tiene un miembro fs::FS&),
  // y ademas asi se construye dentro de begin(), evitando depender del orden de
  // inicializacion de los objetos globales entre unidades de traduccion.
  TFT_eSprite* _spr = nullptr;
  const FontDef* _font = nullptr;
  int16_t _w = 0, _h = 0;              // tamano real del buffer
  int16_t _rx = 0, _ry = 0, _rw = 0, _rh = 0;  // region abierta
  bool _ready = false;
  bool _open = false;
};

extern Canvas canvas;
