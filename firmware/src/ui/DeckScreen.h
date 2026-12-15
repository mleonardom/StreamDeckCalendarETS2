// Pantalla Stream Deck: rejilla de 5x3 teclas de la pagina actual.
//
// FASE 3: dibuja la configuracion embebida (deck/DeckConfig) con rotulo y
// color. Las teclas de pagina se resuelven aqui; las demas acciones se pasan a
// main.cpp por el callback. Los iconos y la configuracion desde LittleFS
// llegan en la fase 6. La interfaz publica tiene la misma forma que
// ScreenMain, para que main.cpp trate las tres pantallas igual.
#pragma once

#include <Arduino.h>

#include "Layout.h"
#include "core/Canvas.h"
#include "deck/DeckConfig.h"

// Tecla del deck soltada. `longPress` distingue mantener >= kLongPressMs.
using DeckKeyFn = void (*)(const deck::Action& action, bool longPress);

class DeckScreen {
 public:
  void begin(Canvas& c);
  void setKeyCallback(DeckKeyFn fn) { _onKey = fn; }

  // Pantalla completa (al entrar en la pantalla o cambiar de tema).
  void redrawAll(Canvas& c);

  // Un paso del bucle de UI: solo repinta lo que cambio.
  void tick(Canvas& c);

  void onTouchDown(int16_t x, int16_t y);
  void onTouchUp();

  // Pulsacion larga del boton fisico: vuelve a la pagina raiz.
  void goHome();

  // Encoder: pagina siguiente / anterior, dando la vuelta.
  void nextPage();
  void prevPage();

 private:
  static constexpr uint32_t kLongPressMs = 1000;
  static constexpr int8_t kNone = -1;
  static constexpr uint16_t kAllKeys = (1u << layout::deck::kCount) - 1;

  int8_t _hit(int16_t x, int16_t y) const;
  void _goTo(uint8_t page);
  void _renderKey(Canvas& c, uint8_t i);
  void _renderBar(Canvas& c);

  uint8_t _page = 0;
  int8_t _pressed = kNone;
  uint32_t _pressedAt = 0;

  // Teclas pendientes de repintar, un bit por tecla.
  uint16_t _dirtyKeys = 0;
  bool _dirtyBar = false;
  bool _usbShown = false;  // estado del USB que muestra la franja

  DeckKeyFn _onKey = nullptr;
};
