// Rejilla de 42 celdas del mes visible, precalculada.
//
// El proyecto anterior tenia getCalendarMonth() devolviendo POR VALOR un array
// de 42 structs (~672 B) y lo llamaba 6 veces por celda -- unas 250 copias, ~170
// KB de memcpy por repintado -- ademas de 126 localtime() por calendario, porque
// cada getter de ESPDateTime llamaba a localtime() por su cuenta.
//
// Aqui la rejilla se construye UNA vez al cambiar de mes (o de dia, o al llegar
// festivos), con aritmetica de calendario pura -- sin localtime, sin mktime, sin
// bucles de +86400 que dependan de la zona horaria -- y se accede por referencia
// constante.
#pragma once

#include <Arduino.h>

#include "Layout.h"

namespace calendar {

enum CellFlags : uint8_t {
  kInMonth = 1 << 0,
  kIsToday = 1 << 1,
  kIsSunday = 1 << 2,
  kHoliday0 = 1 << 3,  // pais 0: tine el numero del dia
  kHoliday1 = 1 << 4,  // pais 1: barra de subrayado
  kHoliday2 = 1 << 5,  // pais 2: barra de subrayado
};

struct Cell {
  uint8_t day;    // 1..31
  uint8_t month;  // 0..11
  uint16_t year;
  uint8_t flags;
};

// 0 = domingo, para que coincida con la columna 0 de la rejilla.
uint8_t dayOfWeek(uint16_t year, uint8_t month, uint8_t day);
uint8_t daysInMonth(uint16_t year, uint8_t month);
bool isLeapYear(uint16_t year);

// Reconstruye la rejilla. today* es la fecha real (para marcar kIsToday); pasar
// todayYear = 0 si aun no hay hora valida.
void build(uint16_t year, uint8_t month, uint16_t todayYear, uint8_t todayMonth,
           uint8_t todayDay);

// Recalcula solo los flags de festivo sobre la rejilla existente y devuelve una
// mascara de bits con las filas (0..5) que cambiaron, para repintar solo esas.
uint8_t refreshHolidayFlags();

const Cell& cell(uint8_t index);
uint16_t shownYear();
uint8_t shownMonth();
bool isBuilt();

}  // namespace calendar
