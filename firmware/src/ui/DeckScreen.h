// Pantalla Stream Deck: rejilla de 5x3 teclas de la pagina actual.
//
// Dibuja la configuracion de deck/DeckConfig (rotulo, color e icono) y ejecuta
// las acciones: las de la placa (HID, MQTT), las de pagina aqui mismo, y las
// de la app (Launch, Text) como evento por usb/HostLink. Los encoders, cuando
// se ve la Deck, hacen lo que diga la pagina actual.
//
// La interfaz publica tiene la misma forma que ScreenMain, para que main.cpp
// trate las tres pantallas igual.
#pragma once

#include <Arduino.h>

#include "Layout.h"
#include "core/Canvas.h"
#include "deck/DeckConfig.h"

class DeckScreen {
 public:
  void begin(Canvas& c);

  // Pantalla completa (al entrar en la pantalla o cambiar de tema).
  void redrawAll(Canvas& c);

  // Un paso del bucle de UI: solo repinta lo que cambio.
  void tick(Canvas& c);

  void onTouchDown(int16_t x, int16_t y);
  void onTouchUp();

  // Encoder con la Deck a la vista: `steps` != 0 es giro, si no, pulsador.
  void onEncoder(uint8_t encoder, int8_t steps, bool pressed);

  // Pulsacion larga del boton fisico: vuelve a la pagina raiz.
  void goHome();

  // Pagina siguiente / anterior, dando la vuelta.
  void nextPage();
  void prevPage();

  // La configuracion ha cambiado (la app subio otra): repintar todo en el
  // siguiente tick, sin salirse de las paginas que existan.
  void onConfigReloaded();

 private:
  static constexpr uint32_t kLongPressMs = 1000;
  static constexpr int8_t kNone = -1;
  static constexpr uint16_t kAllKeys = (1u << layout::deck::kCount) - 1;

  static bool isEmpty(const deck::Key& k);

  int8_t _hit(int16_t x, int16_t y) const;
  void _goTo(uint8_t page);
  void _runPage(uint16_t code);
  void _renderKey(Canvas& c, uint8_t i);
  void _renderBar(Canvas& c);
  void _renderClock(Canvas& c);
  static int16_t _clockKey();

  uint8_t _page = 0;
  int8_t _pressed = kNone;
  uint32_t _pressedAt = 0;

  // Teclas pendientes de repintar, un bit por tecla.
  uint16_t _dirtyKeys = 0;
  bool _dirtyBar = false;
  bool _usbShown = false;  // estado del USB que muestra la franja
  bool _appShown = false;  // idem, de la app
  // Hora que muestra la franja (ver _clockKey()); se repinta al cambiar.
  int16_t _clockShown = -2;
};
