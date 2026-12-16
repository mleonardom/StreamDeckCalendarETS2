#include "ui/ScreenMain.h"

#include "core/Display.h"
#include "core/Theme.h"
#include "model/CalendarModel.h"
#include "model/HolidayStore.h"
#include "model/TimeService.h"

void ScreenMain::begin(Canvas& c) {
  for (uint8_t i = 0; i < layout::scenes::kCount; ++i) _scenes[i].init(i);

  // Sin hora todavia: se muestra el mes en curso segun el RTC (que arranca en
  // 1970) solo cuando haya hora valida. Mientras tanto, un mes vacio seria
  // enganoso, asi que se espera a tick().
  if (timeservice::isValid()) {
    _calendar.showMonth(timeservice::year(), timeservice::month());
  }
  redrawAll(c);
}

void ScreenMain::redrawAll(Canvas& c) {
  display::tft.fillScreen(theme::active().background);

  _clock.markAllDirty();
  _day.markDirty();
  _climate.markDirty();
  _calendar.markDirty();
  _calendar.markHeaderDirty();
  _calendar.markRowsDirty(0x3F);
  _calendar.markLegendDirty();
  _themeButton.markDirty();
  for (auto& s : _scenes) s.markDirty();
  _status.markDirty();

  tick(c);
}

void ScreenMain::_renderIfDirty(Canvas& c, Widget& w, const char* name) {
  const bool dirty = w.isDirty();
  const bool pressDirty = w.isPressDirty();
  if (!dirty && !pressDirty) return;

#ifdef PERF_LOG
  const uint32_t t0 = micros();
#else
  (void)name;
#endif

  if (dirty) {
    w.render(c);
    w.clearDirty();
    w.clearPressDirty();
  } else {
    w.renderPressState(c);
    w.clearPressDirty();
  }

#ifdef PERF_LOG
  const uint32_t dt = micros() - t0;
  Serial.printf("[perf] %-14s %6u us (%.1f ms)\n", name, dt, dt / 1000.0);
#endif
}

void ScreenMain::tick(Canvas& c) {
  // 1. Hora. update() hace el unico localtime del sistema.
  if (timeservice::update()) {
    _clock.update(timeservice::hourChanged(), timeservice::minuteChanged(),
                  timeservice::secondChanged());

    if (!_timeWasValid && timeservice::isValid()) {
      _timeWasValid = true;
      _clock.setTimeValid(true);
      _day.setTimeValid(true);
      _calendar.goToToday();
    } else if (timeservice::dayChanged()) {
      _day.markDirty();
      // Al pasar de dia se reconstruye la rejilla para mover el circulo de hoy.
      _calendar.showMonth(_calendar.shownYear(), _calendar.shownMonth());
    }
  }

  // 2. Destellos de confirmacion y avance de las cuentas atras armadas.
  const uint32_t now = millis();
  _themeButton.tickPress();
  for (auto& s : _scenes) {
    s.tickPress();
    s.tickCountdown(now);
  }
  _calendar.tickButtons();
  _status.tick();

  // 3. Pulsacion larga: se avisa en cuanto se cumple el tiempo, sin esperar a
  //    soltar, para que se note.
  if (_pressed != nullptr && _pressed->pressState() == PressState::Pressed &&
      now - _pressedAt >= kLongPressMs) {
    _pressed->setPressState(PressState::Sending);
  }

  // 4. Repintado de lo sucio.
  _renderIfDirty(c, _clock, "reloj");
  _renderIfDirty(c, _day, "dia");
  _renderIfDirty(c, _climate, "clima");
  _renderIfDirty(c, _calendar, "calendario");
  _renderIfDirty(c, _themeButton, "boton tema");
  static const char* kSceneNames[] = {"escena 1", "escena 2", "escena 3", "escena 4"};
  for (uint8_t i = 0; i < layout::scenes::kCount; ++i) {
    _renderIfDirty(c, _scenes[i], kSceneNames[i]);
  }
  _renderIfDirty(c, _status, "estado");
}

void ScreenMain::onTouchDown(int16_t x, int16_t y) {
  if (_pressed != nullptr || _pressedArrow != WidgetId::None) return;

  _pressedAt = millis();

  // Flechas del calendario primero: estan dentro de la banda de cabecera.
  if (_calendar.prevBounds().contains(x, y)) {
    _pressedArrow = WidgetId::PrevMonth;
    _calendar.setPrevPress(PressState::Pressed);
    return;
  }
  if (_calendar.nextBounds().contains(x, y)) {
    _pressedArrow = WidgetId::NextMonth;
    _calendar.setNextPress(PressState::Pressed);
    return;
  }

  Widget* candidates[] = {&_themeButton, &_clock, &_scenes[0], &_scenes[1], &_scenes[2],
                          &_scenes[3]};
  for (Widget* w : candidates) {
    if (!w->isInteractive() || !w->contains(x, y)) continue;
    if (w == &_scenes[0] || w == &_scenes[1] || w == &_scenes[2] || w == &_scenes[3]) {
      if (!static_cast<SceneButton*>(w)->hasScene()) return;  // hueco sin escena
    }
    _pressed = w;
    w->setPressState(PressState::Pressed);
    return;
  }
}

void ScreenMain::_releasePressed() {
  _pressed = nullptr;
  _pressedArrow = WidgetId::None;
}

void ScreenMain::onTouchUp() {
  const bool longPress = (millis() - _pressedAt) >= kLongPressMs;

  if (_pressedArrow != WidgetId::None) {
    const WidgetId id = _pressedArrow;
    if (id == WidgetId::PrevMonth) {
      _calendar.setPrevPress(PressState::Idle);
      _calendar.prevMonth();
    } else {
      _calendar.setNextPress(PressState::Idle);
      _calendar.nextMonth();
    }
    _releasePressed();
    if (_action) _action(id, longPress);
    return;
  }

  if (_pressed == nullptr) return;

  Widget* w = _pressed;
  const WidgetId id = w->id();

  // Todo vuelve a reposo al soltar. Las escenas se van luego a "enviando" o a
  // "contando", pero eso lo decide la accion, no esta funcion: aqui no se sabe
  // si la escena trae temporizador. Como _action() se llama en la misma vuelta y
  // el repintado no ocurre hasta tick(), este reposo no llega a verse.
  w->setPressState(PressState::Idle);

  _releasePressed();
  if (_action) _action(id, longPress);
}

void ScreenMain::onHolidaysChanged() {
  // Solo se repintan las filas cuyas celdas cambiaron de estado de festivo.
  const uint8_t rows = calendar::refreshHolidayFlags();
  _calendar.markRowsDirty(rows);
  _calendar.markLegendDirty();
}

void ScreenMain::onScenesChanged() {
  // Los botones se renumeran con cada payload, asi que ninguno conserva su
  // estado: el que estuviera contando ya no es la misma escena.
  for (auto& s : _scenes) {
    s.setPressState(PressState::Idle);
    s.markDirty();
  }
}

void ScreenMain::onClimate(float temperature, float humidity) {
  _climate.setReadings(temperature, humidity);
}

void ScreenMain::onThemeChanged() {
  // Un cambio de tema si obliga a repintar todo.
  _themeButton.markDirty();
}

void ScreenMain::onAmPmChanged(bool ampm) { _clock.setAmPm(ampm); }

void ScreenMain::onSceneSending(uint8_t index) {
  if (index >= layout::scenes::kCount) return;
  _scenes[index].setPressState(PressState::Sending);
}

void ScreenMain::onSceneArmed(uint8_t index) {
  if (index >= layout::scenes::kCount) return;
  _scenes[index].setPressState(PressState::Counting);
}

void ScreenMain::onSceneIdle(uint8_t index) {
  if (index >= layout::scenes::kCount) return;
  _scenes[index].setPressState(PressState::Idle);
}

void ScreenMain::onSceneResult(uint8_t index, bool ok) {
  if (index >= layout::scenes::kCount) return;
  _scenes[index].setPressState(ok ? PressState::Ack : PressState::Error);
}
