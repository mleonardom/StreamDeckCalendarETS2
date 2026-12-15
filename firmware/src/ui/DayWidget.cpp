#include "ui/DayWidget.h"

#include "Layout.h"
#include "core/Theme.h"
#include "model/DateStrings.h"
#include "model/TimeService.h"

DayWidget::DayWidget() {
  setBounds(layout::day::kCenterX - 60, layout::day::kY, 120, layout::day::kH);
}

void DayWidget::setTimeValid(bool valid) {
  if (_valid == valid) return;
  _valid = valid;
  markDirty();
}

void DayWidget::render(Canvas& c) {
  const Theme& t = theme::active();
  c.setFont(fonts::Day24);

  if (!_metrics) {
    // Se dimensiona por el nombre mas ancho para que la region no cambie de
    // tamano al cambiar de dia y no queden restos del anterior.
    _w = c.spr().textWidth(datestr::kWidestWeekDay) + 6;
    setBounds(layout::day::kCenterX - _w / 2, layout::day::kY, _w, layout::day::kH);
    _metrics = true;
  }

  const char* text = _valid ? datestr::weekDay(timeservice::weekDay()) : "";

  TFT_eSprite& r = c.open(_bounds.x, _bounds.y, _bounds.w, _bounds.h, t.background);
  r.setTextDatum(TC_DATUM);
  r.setTextColor(t.weekDayForeground, t.background);
  r.drawString(text, _bounds.w / 2, -fonts::Day24.baselineFix + 1);
  c.commit();
}
