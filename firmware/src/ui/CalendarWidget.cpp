#include "ui/CalendarWidget.h"

#include "Layout.h"
#include "core/Theme.h"
#include "model/CalendarModel.h"
#include "model/DateStrings.h"
#include "model/HolidayStore.h"
#include "model/TimeService.h"

namespace lcal = layout::cal;

namespace {

// La banda superior va desde las orejas hasta justo antes de la rejilla, e
// incluye cabecera, botones y la fila de nombres de dia.
constexpr int16_t kHeaderBandY = lcal::kY;
constexpr int16_t kHeaderBandH = lcal::kGridY - lcal::kY;

// Del borde inferior redondeado solo se ve la parte que queda bajo la ultima
// fila de la rejilla.
constexpr int16_t kGridEndY = lcal::kGridY + lcal::kRows * lcal::kCellH;
constexpr int16_t kBottomBandY = kGridEndY;
constexpr int16_t kBottomBandH = (lcal::kY + lcal::kH) - kGridEndY;

constexpr uint32_t kFlashMs = 200;

}  // namespace

CalendarWidget::CalendarWidget() {
  setBounds(lcal::kX, lcal::kY, lcal::kW, lcal::kH + lcal::kLegendH);

  _prevBounds = {lcal::kX, lcal::kHeaderY, lcal::kButtonsW, lcal::kHeaderH};
  _nextBounds = {int16_t(lcal::kX + lcal::kW - lcal::kButtonsW), lcal::kHeaderY,
                 lcal::kButtonsW, lcal::kHeaderH};
}

uint16_t CalendarWidget::shownYear() const { return calendar::shownYear(); }
uint8_t CalendarWidget::shownMonth() const { return calendar::shownMonth(); }

void CalendarWidget::setPrevPress(PressState s) {
  if (_prevPress == s) return;
  _prevPress = s;
  if (s == PressState::Ack || s == PressState::Error) _prevFlashUntil = millis() + kFlashMs;
  _dirtyHeader = true;
  markDirty();
}

void CalendarWidget::setNextPress(PressState s) {
  if (_nextPress == s) return;
  _nextPress = s;
  if (s == PressState::Ack || s == PressState::Error) _nextFlashUntil = millis() + kFlashMs;
  _dirtyHeader = true;
  markDirty();
}

void CalendarWidget::tickButtons() {
  const uint32_t now = millis();
  if ((_prevPress == PressState::Ack || _prevPress == PressState::Error) &&
      now >= _prevFlashUntil) {
    setPrevPress(PressState::Idle);
  }
  if ((_nextPress == PressState::Ack || _nextPress == PressState::Error) &&
      now >= _nextFlashUntil) {
    setNextPress(PressState::Idle);
  }
}

void CalendarWidget::showMonth(uint16_t year, uint8_t month) {
  const bool haveTime = timeservice::isValid();
  calendar::build(year, month, haveTime ? timeservice::year() : 0,
                  haveTime ? timeservice::month() : 0,
                  haveTime ? timeservice::monthDay() : 0);
  _dirtyRows = 0x3F;
  _dirtyHeader = true;
  _dirtyBottom = true;
  _dirtyLegend = true;
  markDirty();
}

void CalendarWidget::nextMonth() {
  uint16_t y = calendar::shownYear();
  uint8_t m = calendar::shownMonth();
  if (m == 11) {
    m = 0;
    ++y;
  } else {
    ++m;
  }
  showMonth(y, m);
}

void CalendarWidget::prevMonth() {
  uint16_t y = calendar::shownYear();
  uint8_t m = calendar::shownMonth();
  if (m == 0) {
    m = 11;
    --y;
  } else {
    --m;
  }
  showMonth(y, m);
}

void CalendarWidget::goToToday() {
  if (!timeservice::isValid()) return;
  showMonth(timeservice::year(), timeservice::month());
}

void CalendarWidget::markRowsDirty(uint8_t rowMask) {
  if (rowMask == 0) return;
  _dirtyRows |= rowMask;
  markDirty();
}

void CalendarWidget::markLegendDirty() {
  _dirtyLegend = true;
  markDirty();
}

void CalendarWidget::markHeaderDirty() {
  _dirtyHeader = true;
  markDirty();
}

uint16_t CalendarWidget::_dayColor(uint8_t flags) const {
  const Theme& t = theme::active();
  if (!(flags & calendar::kInMonth)) return t.calendarInactiveDay;
  // El pais 0 tine el numero del dia; los paises 1 y 2 usan barra.
  if (flags & calendar::kHoliday0) return t.calendarHolidayDay;
  if (flags & calendar::kIsSunday) return t.calendarSunday;
  return t.calendarActiveDay;
}

void CalendarWidget::_renderHeaderBand(Canvas& c) {
  const Theme& t = theme::active();

  TFT_eSprite& r = c.open(lcal::kX, kHeaderBandY, lcal::kW, kHeaderBandH, t.background);

  const int16_t headerY = lcal::kHeaderY - kHeaderBandY;

  // Cabecera redondeada. Las esquinas de abajo quedan tapadas por el cuerpo,
  // igual que en el diseno original.
  r.fillSmoothRoundRect(0, headerY, lcal::kW, lcal::kHeaderH + lcal::kRadius,
                        lcal::kRadius, t.calendarHeaderBackground, t.background);

  // Orejas de la carpeta, que sobresalen por encima.
  const int16_t lugXs[2] = {lcal::kLugMargin, int16_t(lcal::kW - lcal::kLugMargin - lcal::kLugW)};
  for (int16_t lx : lugXs) {
    r.fillSmoothRoundRect(lx, 0, lcal::kLugW, lcal::kLugH, lcal::kLugRadius,
                          t.calendarLugBorder, t.background);
    r.fillSmoothRoundRect(lx + lcal::kLugBorder, lcal::kLugBorder,
                          lcal::kLugW - lcal::kLugBorder * 2,
                          lcal::kLugH - lcal::kLugBorder * 2,
                          lcal::kLugRadius - lcal::kLugBorder, t.calendarLugBackground,
                          t.calendarLugBorder);
  }

  // Titulo y flechas.
  c.setFont(fonts::Header24);
  r.setTextDatum(CC_DATUM);
  const int16_t titleY = headerY + lcal::kHeaderH / 2 - fonts::Header24.baselineFix;

  char title[24];
  snprintf(title, sizeof(title), "%s %u", datestr::monthShort(calendar::shownMonth()),
           calendar::shownYear());
  r.setTextColor(t.calendarHeaderForeground, t.calendarHeaderBackground);
  r.drawString(title, lcal::kW / 2, titleY);

  // El feedback de las flechas es un resalte del fondo bajo la flecha pulsada.
  auto arrow = [&](const char* glyph, int16_t cx, PressState st) {
    uint16_t bg = t.calendarHeaderBackground;
    uint16_t fg = t.calendarHeaderForeground;
    if (st == PressState::Pressed) {
      bg = t.calendarHeaderForeground;
      fg = t.calendarHeaderBackground;
      r.fillSmoothRoundRect(cx - lcal::kButtonsW / 2 + 2, headerY + 3,
                            lcal::kButtonsW - 4, lcal::kHeaderH - 6, 6, bg,
                            t.calendarHeaderBackground);
    }
    r.setTextColor(fg, bg);
    r.drawString(glyph, cx, titleY);
  };
  arrow("<", lcal::kButtonsW / 2, _prevPress);
  arrow(">", lcal::kW - lcal::kButtonsW / 2, _nextPress);

  // Fondo del cuerpo tras la cabecera + fila con los nombres de los dias.
  const int16_t namesY = lcal::kBodyY - kHeaderBandY;
  r.fillRect(0, namesY, lcal::kW, kHeaderBandH - namesY, t.calendarBackground);

  c.setFont(fonts::Tiny8);
  r.setTextDatum(CC_DATUM);
  const int16_t nameCenterY = namesY + lcal::kDaysNameH / 2 - fonts::Tiny8.baselineFix;
  for (uint8_t i = 0; i < lcal::kCols; ++i) {
    r.setTextColor(i == 0 ? t.sundayWeekDayLabel : t.weekDayLabel, t.calendarBackground);
    r.drawString(datestr::weekDay3(i), i * lcal::kCellW + lcal::kCellW / 2, nameCenterY);
  }

  c.commit();
}

void CalendarWidget::_drawDayCell(TFT_eSprite& r, Canvas& c, uint8_t index,
                                  int16_t cellX) {
  const Theme& t = theme::active();
  const calendar::Cell& cell = calendar::cell(index);

  const int16_t cx = cellX + lcal::kCellW / 2;
  const int16_t cy = lcal::kCellH / 2 - 1;

  // Anillo del dia actual. El diametro EXTERIOR se ajusta a la celda: como cada
  // fila se dibuja en su propia banda, lo que sobresalga por arriba o por abajo
  // no invade la fila vecina, simplemente se pierde. El diseno original podia
  // desbordar porque pintaba directo al panel.
  if (cell.flags & calendar::kIsToday) {
    const int16_t cellMin = lcal::kCellW < lcal::kCellH ? lcal::kCellW : lcal::kCellH;
    const int16_t outer = cellMin - 2;
    const int16_t inner = outer - lcal::kTodayRingWidth * 2;
    r.fillSmoothCircle(cx, cy, outer / 2, t.currentDayCircle, t.calendarBackground);
    r.fillSmoothCircle(cx, cy, inner / 2, t.calendarBackground, t.currentDayCircle);
  }

  c.setFont(fonts::Body16);
  r.setTextDatum(CC_DATUM);
  r.setTextColor(_dayColor(cell.flags), t.calendarBackground);

  char buf[4];
  snprintf(buf, sizeof(buf), "%u", cell.day);
  r.drawString(buf, cx, cy - fonts::Body16.baselineFix);

  // Barras de festivo de los paises 1 y 2. Si el dia es festivo en ambos, la
  // celda se parte en dos medias barras.
  const bool h1 = cell.flags & calendar::kHoliday1;
  const bool h2 = cell.flags & calendar::kHoliday2;
  if (!h1 && !h2) return;

  const int16_t barY = lcal::kCellH - lcal::kHolidayLineH - lcal::kHolidayLinePad + 1;
  const int16_t fullW = lcal::kCellW - lcal::kHolidayLinePad * 2 - 1;
  const int16_t halfW = (fullW - 1) / 2;

  if (h1) {
    r.fillRect(cellX + lcal::kHolidayLinePad, barY, h2 ? halfW : fullW,
               lcal::kHolidayLinePad, holidays::country(1).color);
  }
  if (h2) {
    const int16_t x = h1 ? cellX + lcal::kHolidayLinePad + halfW + 1
                         : cellX + lcal::kHolidayLinePad;
    r.fillRect(x, barY, h1 ? halfW : fullW, lcal::kHolidayLinePad,
               holidays::country(2).color);
  }
}

void CalendarWidget::_renderWeekRow(Canvas& c, uint8_t row) {
  const Theme& t = theme::active();
  const int16_t y = lcal::kGridY + row * lcal::kCellH;

  TFT_eSprite& r = c.open(lcal::kX, y, lcal::kW, lcal::kCellH, t.calendarBackground);

  // Separadores verticales de columna y linea superior de fila.
  for (uint8_t i = 1; i < lcal::kCols; ++i) {
    r.drawFastVLine(i * lcal::kCellW, 0, lcal::kCellH, t.calendarLine);
  }
  r.drawFastHLine(0, 0, lcal::kW, t.calendarLine);

  for (uint8_t col = 0; col < lcal::kCols; ++col) {
    _drawDayCell(r, c, row * lcal::kCols + col, col * lcal::kCellW);
  }

  c.commit();
}

void CalendarWidget::_renderBottomBand(Canvas& c) {
  const Theme& t = theme::active();
  if (kBottomBandH <= 0) return;

  TFT_eSprite& r = c.open(lcal::kX, kBottomBandY, lcal::kW, kBottomBandH, t.background);
  // El rectangulo se dibuja con origen negativo para que solo entren en la
  // region las esquinas redondeadas de abajo.
  r.fillSmoothRoundRect(0, -lcal::kBottomH, lcal::kW, lcal::kBottomH * 2, lcal::kRadius,
                        t.calendarHeaderBackground, t.background);
  c.commit();
}

void CalendarWidget::_renderLegend(Canvas& c) {
  const Theme& t = theme::active();

  const int16_t x = lcal::kLegendX;
  const int16_t y = lcal::kLegendY - fonts::Tiny8.baselineFix;
  // La region se corta en el borde derecho del calendario. Si se extendiera mas
  // (antes llegaba al ancho del buffer) invadiria la columna de los botones de
  // escena, y como la leyenda se repinta cuando llegan los festivos por MQTT,
  // borraba el texto de los botones que ya estaban pintados.
  const int16_t w = (lcal::kX + lcal::kW) - x;

  TFT_eSprite& r = c.open(x, y, w, lcal::kLegendH, t.background);

  if (!holidays::hasData(1) && !holidays::hasData(2)) {
    c.commit();
    return;
  }

  c.setFont(fonts::Tiny8);
  r.setTextDatum(TL_DATUM);
  r.setTextColor(t.calendarLegendTitle, t.background);
  r.drawString("Festivos:", 0, 0);

  int16_t cursor = r.textWidth("Festivos:") + lcal::kLegendMargin;
  const int16_t rectY = fonts::Tiny8.baselineFix;

  for (uint8_t i = 1; i <= 2; ++i) {
    if (!holidays::hasData(i)) continue;
    const holidays::CountryHolidays& country = holidays::country(i);

    r.setTextColor(t.calendarLegendLabel, t.background);
    r.drawString(country.label, cursor, 0);
    cursor += r.textWidth(country.label) + r.textWidth(" ");

    r.fillRect(cursor, rectY, lcal::kLegendRectW, lcal::kLegendRectH, country.color);
    cursor += lcal::kLegendRectW + lcal::kLegendMargin;
  }

  c.commit();
}

void CalendarWidget::render(Canvas& c) {
  if (!calendar::isBuilt()) return;

  if (_dirtyHeader) {
    _renderHeaderBand(c);
    _dirtyHeader = false;
  }
  for (uint8_t row = 0; row < lcal::kRows; ++row) {
    if (_dirtyRows & (1 << row)) _renderWeekRow(c, row);
  }
  _dirtyRows = 0;

  if (_dirtyBottom) {
    _renderBottomBand(c);
    _dirtyBottom = false;
  }
  if (_dirtyLegend) {
    _renderLegend(c);
    _dirtyLegend = false;
  }
}
