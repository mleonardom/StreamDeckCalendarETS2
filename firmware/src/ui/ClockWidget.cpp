#include "ui/ClockWidget.h"

#include "Layout.h"
#include "core/Theme.h"
#include "model/TimeService.h"

namespace {
constexpr int16_t kX = layout::clock::kX;
constexpr int16_t kY = layout::clock::kY;
}  // namespace

ClockWidget::ClockWidget() {
  setId(WidgetId::Clock);
  // El alto real se ajusta cuando se conocen las metricas de la fuente.
  setBounds(kX, kY, layout::kScreenW - kX, layout::clock::kH);
}

void ClockWidget::setAmPm(bool on) {
  if (_ampm == on) return;
  _ampm = on;
  // Cambia tanto la hora mostrada (12h vs 24h) como la etiqueta.
  _sub |= kHoursMinutes | kAmPm;
  markDirty();
}

void ClockWidget::setTimeValid(bool valid) {
  if (_valid == valid) return;
  _valid = valid;
  // Todas las subregiones pasan de marcadores a valores reales. Hay que
  // forzarlas explicitamente: si en este mismo tick ya se marco solo kSeconds,
  // render() no repintaria las horas y se quedarian en "--:--".
  _sub = kAll;
  markDirty();
}

bool ClockWidget::update(bool hourChanged, bool minuteChanged, bool secondChanged) {
  if (hourChanged) _sub |= kHoursMinutes | kAmPm;
  if (minuteChanged) _sub |= kHoursMinutes;
  if (secondChanged) _sub |= kSeconds;
  if (_sub != 0) markDirty();
  return _sub != 0;
}

void ClockWidget::_computeMetrics(Canvas& c) {
  if (_metrics) return;

  c.setFont(fonts::Clock48);
  TFT_eSprite& g = c.spr();
  _hmW = g.textWidth("00:00") + 4;
  // Alto explicito, no fontHeight(): ver el comentario en layout::clock::kHmH.
  _hmH = layout::clock::kHmH;

  c.setFont(fonts::Body20);
  _secW = g.textWidth("00") + 3;
  _secH = g.fontHeight() + 3;
  // "AM" es mas ancho que "PM" en esta fuente; dimensionar solo por "PM"
  // recortaba la A por la derecha.
  const int16_t amW = g.textWidth("AM");
  const int16_t pmW = g.textWidth("PM");
  _apW = (amW > pmW ? amW : pmW) + 3;
  _apH = g.fontHeight() + 3;

  // Los segundos y el AM/PM comparten ANCHO de columna y se centran en ella.
  // Antes cada region se dimensionaba por su propio texto y, como "AM"/"PM" son
  // mas anchos que dos digitos en esta fuente, el bloque de abajo sobresalia por
  // la derecha y parecia de otro tamano.
  const int16_t colW = (_secW > _apW ? _secW : _apW);
  _secW = colW;
  _apW = colW;

  _secX = kX + _hmW + layout::clock::kSecondsLeftMargin;
  _apX = _secX;
  // Alineado a la LINEA BASE de los digitos de la hora, no al fondo de la
  // region: kHmH lleva holgura y el AM/PM quedaba unos pixeles por debajo.
  _apY = kY + layout::clock::kGlyphH - _apH;

  setBounds(kX, kY, (_secX + _secW) - kX, _hmH);
  _metrics = true;
}

void ClockWidget::_renderHoursMinutes(Canvas& c) {
  const Theme& t = theme::active();
  c.setFont(fonts::Clock48);

  char buf[8];
  if (!_valid) {
    strcpy(buf, "--:--");
  } else {
    int h = timeservice::hours();
    if (_ampm) {
      if (h == 0) h = 12;
      else if (h > 12) h -= 12;
    }
    snprintf(buf, sizeof(buf), "%d:%02d", h, timeservice::minutes());
  }

  TFT_eSprite& r = c.open(kX, kY, _hmW, _hmH, t.background);
  r.setTextDatum(TR_DATUM);
  r.setTextColor(t.clockForeground, t.background);
  r.drawString(buf, _hmW - 2, 0);
  c.commit();
}

void ClockWidget::_renderSeconds(Canvas& c) {
  const Theme& t = theme::active();
  c.setFont(fonts::Body20);

  char buf[4];
  if (_valid) {
    snprintf(buf, sizeof(buf), "%02d", timeservice::seconds());
  } else {
    strcpy(buf, "--");
  }

  TFT_eSprite& r = c.open(_secX, kY, _secW, _secH, t.background);
  r.setTextDatum(TC_DATUM);  // centrado en la columna que comparte con el AM/PM
  r.setTextColor(t.clockForeground, t.background);
  r.drawString(buf, _secW / 2, -fonts::Body20.baselineFix);
  c.commit();
}

void ClockWidget::_renderAmPm(Canvas& c) {
  const Theme& t = theme::active();
  c.setFont(fonts::Body20);

  TFT_eSprite& r = c.open(_apX, _apY, _apW, _apH, t.background);
  if (_ampm && _valid) {
    // EXACTAMENTE el mismo tratamiento vertical que los segundos: TC + la
    // correccion de linea base de la fuente. La posicion la fija _apY.
    //
    // No usar un datum de fondo (BC/BR): esos posicionan con fontHeight(), que
    // en estos .vlw no es fiable, y el texto acaba medio fuera de la region.
    r.setTextDatum(TC_DATUM);
    r.setTextColor(t.ampmForeground, t.background);
    r.drawString(timeservice::hours() >= 12 ? "PM" : "AM", _apW / 2,
                 -fonts::Body20.baselineFix);
  }
  c.commit();
}

void ClockWidget::render(Canvas& c) {
  _computeMetrics(c);

  // Un repintado completo (cambio de tema, de formato AM/PM) toca todo.
  if (_sub == 0) _sub = kAll;

  if (_sub & kHoursMinutes) _renderHoursMinutes(c);
  if (_sub & kSeconds) _renderSeconds(c);
  if (_sub & kAmPm) _renderAmPm(c);

  _sub = 0;
}

void ClockWidget::renderPressState(Canvas& c) {
  // El reloj no cambia de aspecto al pulsarlo; el feedback es que el formato
  // AM/PM cambia de inmediato al soltar.
  (void)c;
}
