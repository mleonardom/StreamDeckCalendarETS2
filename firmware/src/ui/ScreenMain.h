// Pantalla principal: compone los widgets, reparte el repintado por regiones
// sucias y traduce los eventos del tactil en acciones.
//
// La diferencia clave con el firmware anterior es que aqui nadie repinta "todo"
// salvo un cambio de tema: cada tick solo toca lo que cambio.
#pragma once

#include "Layout.h"
#include "ui/CalendarWidget.h"
#include "ui/ClimateWidget.h"
#include "ui/ClockWidget.h"
#include "ui/DayWidget.h"
#include "ui/SceneButton.h"
#include "ui/StatusOverlay.h"
#include "ui/ThemeButton.h"

// El widget pulsado se notifica al soltar. `longPress` distingue mantener.
using WidgetActionFn = void (*)(WidgetId id, bool longPress);

class ScreenMain {
 public:
  void begin(Canvas& c);
  void setActionCallback(WidgetActionFn fn) { _action = fn; }

  // Repinta la pantalla completa (arranque, cambio de tema).
  void redrawAll(Canvas& c);

  // Un paso del bucle de UI: tiempo, destellos y regiones sucias.
  void tick(Canvas& c);

  // Entrada del tactil ya decodificada.
  void onTouchDown(int16_t x, int16_t y);
  void onTouchUp();

  // Notificaciones del modelo (las invoca la app al drenar la cola de red).
  void onHolidaysChanged();
  void onScenesChanged();
  void onClimate(float temperature, float humidity);
  void onThemeChanged();
  void onAmPmChanged(bool ampm);

  // Estado de una escena despues del toque. Lo decide la accion de main.cpp, no
  // el tactil: solo alli se sabe si la escena trae temporizador y si ya habia
  // una cuenta atras corriendo.
  void onSceneSending(uint8_t index);  // publicada, esperando al broker
  void onSceneArmed(uint8_t index);    // cuenta atras en marcha
  void onSceneIdle(uint8_t index);     // cancelada, de vuelta a reposo

  // Resultado real de publicar una escena: cierra el ciclo Sending -> Ack/Error.
  void onSceneResult(uint8_t index, bool ok);

  ClockWidget& clock() { return _clock; }
  CalendarWidget& calendar() { return _calendar; }
  StatusOverlay& status() { return _status; }

 private:
  // `name` solo se usa con -DPERF_LOG, para poder comparar cada region contra
  // el baseline del firmware anterior con las mismas etiquetas.
  void _renderIfDirty(Canvas& c, Widget& w, const char* name);
  void _releasePressed();

  ClockWidget _clock;
  DayWidget _day;
  ClimateWidget _climate;
  CalendarWidget _calendar;
  ThemeButton _themeButton;
  SceneButton _scenes[layout::scenes::kCount];
  StatusOverlay _status;

  Widget* _pressed = nullptr;
  WidgetId _pressedArrow = WidgetId::None;  // < y > no son Widgets propios
  uint32_t _pressedAt = 0;
  bool _timeWasValid = false;

  WidgetActionFn _action = nullptr;

  static constexpr uint32_t kLongPressMs = 2000;
};
