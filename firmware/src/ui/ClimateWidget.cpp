#include "ui/ClimateWidget.h"

#include <math.h>

#include "Layout.h"
#include "core/Theme.h"

namespace lc = layout::climate;

ClimateWidget::ClimateWidget() {
  setBounds(lc::kX, lc::kY, layout::kScreenW - lc::kX - 4, lc::kH);
}

void ClimateWidget::setValid(bool valid) {
  if (_valid == valid) return;
  _valid = valid;
  markDirty();
}

bool ClimateWidget::setReadings(float temperature, float humidity) {
  const bool changed = !_valid || fabsf(temperature - _temperature) >= 0.1f ||
                       fabsf(humidity - _humidity) >= 1.0f;
  _temperature = temperature;
  _humidity = humidity;
  if (!_valid) _valid = true;
  if (changed) markDirty();
  return changed;
}

void ClimateWidget::render(Canvas& c) {
  const Theme& t = theme::active();

  TFT_eSprite& r = c.open(_bounds.x, _bounds.y, _bounds.w, _bounds.h, t.background);

  // Linea vertical de separacion.
  r.fillRect(0, 0, lc::kLineW, _bounds.h, t.temperatureForeground);

  const int16_t iconX = lc::kLineW + lc::kIconLeftMargin;
  const int16_t tempIconY = (_bounds.h - lc::kMargin) / 2 - lc::kIconH;
  const int16_t humIconY = (_bounds.h + lc::kMargin) / 2;

  r.setSwapBytes(true);
  r.pushImage(iconX, tempIconY, lc::kIconW, lc::kIconH, t.iconThermostat);
  r.pushImage(iconX, humIconY, lc::kIconW, lc::kIconH, t.iconWaterDrop);

  c.setFont(fonts::Body20);
  r.setTextDatum(TL_DATUM);

  const int16_t textX = iconX + lc::kIconW + lc::kIconLeftMargin;
  const int16_t tempTextY = tempIconY + 2 - fonts::Body20.baselineFix;
  const int16_t humTextY = humIconY + 2 - fonts::Body20.baselineFix;

  r.setTextColor(t.temperatureForeground, t.background);
  r.drawString("TEMP:", textX, tempTextY);
  const int16_t tempValueX = textX + r.textWidth("TEMP:") + lc::kIconLeftMargin;

  r.setTextColor(t.humidityForeground, t.background);
  r.drawString("HUM:", textX, humTextY);
  const int16_t humValueX = textX + r.textWidth("HUM:") + lc::kIconLeftMargin;

  char buf[12];
  if (_valid) {
    snprintf(buf, sizeof(buf), "%.1f°", _temperature);
  } else {
    strcpy(buf, "--.-°");
  }
  r.setTextColor(t.temperatureForeground, t.background);
  r.drawString(buf, tempValueX, tempTextY);

  if (_valid) {
    snprintf(buf, sizeof(buf), "%.0f%%", _humidity);
  } else {
    strcpy(buf, "--%");
  }
  r.setTextColor(t.humidityForeground, t.background);
  r.drawString(buf, humValueX, humTextY);

  c.commit();
}
