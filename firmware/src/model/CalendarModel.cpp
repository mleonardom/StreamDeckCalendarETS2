#include "model/CalendarModel.h"

#include "model/HolidayStore.h"

namespace calendar {
namespace {

Cell g_cells[layout::cal::kCells];
uint16_t g_year = 0;
uint8_t g_month = 0;
bool g_built = false;

constexpr uint8_t kMonthDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

// Aplica los tres paises de festivos a una celda y devuelve los flags.
uint8_t holidayFlagsFor(const Cell& c) {
  uint8_t flags = 0;
  if (holidays::isHoliday(0, c.year, c.month, c.day)) flags |= kHoliday0;
  if (holidays::isHoliday(1, c.year, c.month, c.day)) flags |= kHoliday1;
  if (holidays::isHoliday(2, c.year, c.month, c.day)) flags |= kHoliday2;
  return flags;
}

}  // namespace

bool isLeapYear(uint16_t y) { return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0); }

uint8_t daysInMonth(uint16_t year, uint8_t month) {
  if (month > 11) return 30;
  if (month == 1 && isLeapYear(year)) return 29;
  return kMonthDays[month];
}

// Algoritmo de Sakamoto. Exacto y sin dependencias de zona horaria, a
// diferencia del bucle de time_count += 86400 que usaba el codigo anterior.
uint8_t dayOfWeek(uint16_t year, uint8_t month, uint8_t day) {
  static const uint8_t t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  uint16_t y = year;
  if (month < 2) y -= 1;
  return static_cast<uint8_t>((y + y / 4 - y / 100 + y / 400 + t[month] + day) % 7);
}

void build(uint16_t year, uint8_t month, uint16_t todayYear, uint8_t todayMonth,
           uint8_t todayDay) {
  if (month > 11) return;

  g_year = year;
  g_month = month;

  // La rejilla empieza en el domingo anterior (o igual) al dia 1.
  const uint8_t lead = dayOfWeek(year, month, 1);

  // Mes anterior, para rellenar las celdas de cabeza.
  uint16_t prevYear = (month == 0) ? year - 1 : year;
  uint8_t prevMonth = (month == 0) ? 11 : month - 1;
  const uint8_t prevDays = daysInMonth(prevYear, prevMonth);

  const uint8_t curDays = daysInMonth(year, month);

  uint16_t nextYear = (month == 11) ? year + 1 : year;
  uint8_t nextMonth = (month == 11) ? 0 : month + 1;

  for (uint8_t i = 0; i < layout::cal::kCells; ++i) {
    Cell& c = g_cells[i];

    if (i < lead) {
      c.day = prevDays - lead + 1 + i;
      c.month = prevMonth;
      c.year = prevYear;
      c.flags = 0;
    } else if (i < lead + curDays) {
      c.day = i - lead + 1;
      c.month = month;
      c.year = year;
      c.flags = kInMonth;
    } else {
      c.day = i - lead - curDays + 1;
      c.month = nextMonth;
      c.year = nextYear;
      c.flags = 0;
    }

    if (i % layout::cal::kCols == 0) c.flags |= kIsSunday;

    if (todayYear != 0 && c.year == todayYear && c.month == todayMonth &&
        c.day == todayDay) {
      c.flags |= kIsToday;
    }

    c.flags |= holidayFlagsFor(c);
  }

  g_built = true;
}

uint8_t refreshHolidayFlags() {
  if (!g_built) return 0;

  constexpr uint8_t kHolidayMask = kHoliday0 | kHoliday1 | kHoliday2;
  uint8_t dirtyRows = 0;

  for (uint8_t i = 0; i < layout::cal::kCells; ++i) {
    Cell& c = g_cells[i];
    uint8_t before = c.flags & kHolidayMask;
    uint8_t after = holidayFlagsFor(c);
    if (before != after) {
      c.flags = (c.flags & ~kHolidayMask) | after;
      dirtyRows |= (1 << (i / layout::cal::kCols));
    }
  }
  return dirtyRows;
}

const Cell& cell(uint8_t index) {
  static const Cell kEmpty = {};
  return index < layout::cal::kCells ? g_cells[index] : kEmpty;
}

uint16_t shownYear() { return g_year; }
uint8_t shownMonth() { return g_month; }
bool isBuilt() { return g_built; }

}  // namespace calendar
