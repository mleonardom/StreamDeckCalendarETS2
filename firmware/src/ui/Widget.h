// Base de los elementos de interfaz.
//
// Dos cosas que el proyecto anterior no tenia:
//
// 1. Marca de "sucio". Antes cada repintado era total y sincrono; aqui cada
//    widget declara que necesita redibujarse y el bucle de UI solo toca esos.
// 2. Estado de presion visible. Antes setPress() solo guardaba millis() y no
//    dibujaba nada, asi que al tocar un boton no pasaba nada hasta que la
//    accion terminaba.
#pragma once

#include <Arduino.h>

#include "core/Canvas.h"

enum class WidgetId : uint8_t {
  None = 0,
  Scene1,
  Scene2,
  Scene3,
  Scene4,
  ThemeButton,
  Clock,
  PrevMonth,
  NextMonth,
};

// Ciclo de vida de una pulsacion. Sending/Ack/Error solo los usan los widgets
// que publican por MQTT.
enum class PressState : uint8_t {
  Idle = 0,
  Pressed,   // dedo abajo: se repinta al instante
  Sending,   // publicado, esperando resultado
  Ack,       // confirmado: destello breve
  Error,     // fallo: destello breve
  Counting,  // escena armada con "timer": el boton hace de barra de progreso
};

struct Rect {
  int16_t x = 0, y = 0, w = 0, h = 0;

  bool contains(int16_t px, int16_t py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};

class Widget {
 public:
  virtual ~Widget() = default;

  // Dibuja el widget entero. Solo se llama si isDirty().
  virtual void render(Canvas& c) = 0;

  // Repinta solo lo necesario para reflejar el estado de presion. Por omision
  // repinta todo; los widgets con feedback lo afinan.
  virtual void renderPressState(Canvas& c) { render(c); }

  const Rect& bounds() const { return _bounds; }
  WidgetId id() const { return _id; }

  bool isDirty() const { return _dirty; }
  void markDirty() { _dirty = true; }
  void clearDirty() { _dirty = false; }

  bool isPressDirty() const { return _pressDirty; }
  void clearPressDirty() { _pressDirty = false; }

  bool isInteractive() const { return _id != WidgetId::None; }
  // Zona de toque = rectangulo dibujado + _hitPad por cada lado.
  bool contains(int16_t x, int16_t y) const {
    return x >= _bounds.x - _hitPad && x < _bounds.x + _bounds.w + _hitPad &&
           y >= _bounds.y - _hitPad && y < _bounds.y + _bounds.h + _hitPad;
  }

  PressState pressState() const { return _press; }

  void setPressState(PressState s) {
    if (_press == s) return;
    _press = s;
    _pressDirty = true;
    if (s == PressState::Ack || s == PressState::Error) {
      _flashUntil = millis() + kFlashMs;
    }
  }

  // Devuelve el destello a Idle cuando expira. Llamar desde el bucle de UI.
  void tickPress() {
    if ((_press == PressState::Ack || _press == PressState::Error) &&
        millis() >= _flashUntil) {
      setPressState(PressState::Idle);
    }
  }

 protected:
  void setBounds(int16_t x, int16_t y, int16_t w, int16_t h) {
    _bounds = {x, y, w, h};
  }
  void setId(WidgetId id) { _id = id; }
  // Margen extra de toque, para botones pequenos o pegados al borde.
  void setHitPad(int16_t pad) { _hitPad = pad; }

  static constexpr uint16_t kFlashMs = 350;

  Rect _bounds;
  int16_t _hitPad = 0;
  WidgetId _id = WidgetId::None;
  PressState _press = PressState::Idle;
  bool _dirty = true;
  bool _pressDirty = false;
  uint32_t _flashUntil = 0;
};
