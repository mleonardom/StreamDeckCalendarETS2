#include "model/DateStrings.h"

namespace datestr {
namespace {

const char* const kWeekDays[7] = {"Domingo", "Lunes",   "Martes", "Miércoles",
                                  "Jueves",  "Viernes", "Sábado"};

const char* const kWeekDays3[7] = {"Dom", "Lun", "Mar", "Mie", "Jue", "Vie", "Sab"};

const char* const kMonths[12] = {"Enero", "Febrero",    "Marzo",   "Abril",
                                 "Mayo",  "Junio",      "Julio",   "Agosto",
                                 "Septiembre", "Octubre", "Noviembre", "Diciembre"};

const char* const kMonthsShort[12] = {"Ene.", "Feb.", "Mar.",  "Abr.", "Mayo", "Jun.",
                                      "Jul.", "Ago.", "Sept.", "Oct.", "Nov.", "Dic."};

}  // namespace

const char* weekDay(uint8_t day) { return day < 7 ? kWeekDays[day] : "?"; }
const char* weekDay3(uint8_t day) { return day < 7 ? kWeekDays3[day] : "?"; }
const char* month(uint8_t m) { return m < 12 ? kMonths[m] : "?"; }
const char* monthShort(uint8_t m) { return m < 12 ? kMonthsShort[m] : "?"; }

}  // namespace datestr
