// Reloj: HH:MM grande, segundos y AM/PM pequenos al lado.
//
// Se reparte en tres subregiones independientes para que el tick de cada
// segundo repinte solo los ~40x24 px de los segundos, no el reloj entero. En el
// firmware anterior ese tick costaba 192 ms porque recargaba el .vlw desde
// SPIFFS cada vez.
#pragma once

#include "ui/Widget.h"

class ClockWidget : public Widget {
 public:
  ClockWidget();

  void render(Canvas& c) override;
  void renderPressState(Canvas& c) override;

  // Repintado completo (la pantalla se acaba de borrar). No basta markDirty():
  // si en el mismo tick pasa un segundo, _sub queda en kSeconds, render() pinta
  // solo los segundos y la hora se queda del color del fondo (negra en el tema
  // oscuro). Pasaba al volver al calendario y al cambiar de tema.
  void markAllDirty() {
    _sub = kAll;
    markDirty();
  }

  // Marca sucio solo lo que cambio. Devuelve true si hay algo que repintar.
  bool update(bool hourChanged, bool minuteChanged, bool secondChanged);

  void setAmPm(bool on);
  bool amPm() const { return _ampm; }

  // Sin hora valida todavia: muestra marcadores en vez de un 00:00 falso.
  void setTimeValid(bool valid);

 private:
  enum DirtyBits : uint8_t {
    kHoursMinutes = 1 << 0,
    kSeconds = 1 << 1,
    kAmPm = 1 << 2,
    kAll = kHoursMinutes | kSeconds | kAmPm,
  };

  void _computeMetrics(Canvas& c);
  void _renderHoursMinutes(Canvas& c);
  void _renderSeconds(Canvas& c);
  void _renderAmPm(Canvas& c);

  bool _ampm = false;
  bool _valid = false;
  bool _metrics = false;
  uint8_t _sub = kAll;

  int16_t _hmW = 0, _hmH = 0;
  int16_t _secX = 0, _secW = 0, _secH = 0;
  int16_t _apX = 0, _apY = 0, _apW = 0, _apH = 0;
};
