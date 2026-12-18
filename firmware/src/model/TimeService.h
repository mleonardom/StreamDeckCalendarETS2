// Fuente unica de la hora.
//
// Sustituye a ESPDateTime, cuyos getters llamaban a localtime() cada uno por su
// cuenta (DateTime.h:54-102). En el firmware anterior, solo timeHasChanges()
// provocaba 6 localtime() por vuelta de loop(), y drawCalendar() otros 126.
//
// Aqui se hace UN localtime_r por segundo y todo el mundo lee el struct tm
// cacheado.
#pragma once

#include <Arduino.h>
#include <time.h>

namespace timeservice {

// Zona horaria y servidor NTP heredados de DeskScreenP/src/DateTimeController.cpp:9-11.
constexpr const char* kTimezone = "<-05>5";
constexpr const char* kNtpServer = "time3.google.com";

void begin();

// Llamar desde el bucle de UI. Devuelve true si el segundo cambio.
bool update();

// Flags del ultimo update(). Validos hasta el siguiente.
bool secondChanged();
bool minuteChanged();
bool hourChanged();
bool dayChanged();

// true en cuanto NTP entrego una hora plausible.
bool isValid();

const struct tm& now();

// Hora actual sin pasar por update(): no gasta los avisos de cambio, que son
// del calendario. Para las pantallas que se ven mientras el no corre (la Deck):
// si llamaran a update(), al volver el calendario no sabria que cambio el dia.
// False si aun no hay hora.
bool peek(struct tm* out);

inline uint8_t hours() { return now().tm_hour; }
inline uint8_t minutes() { return now().tm_min; }
inline uint8_t seconds() { return now().tm_sec; }
inline uint8_t monthDay() { return now().tm_mday; }
inline uint8_t month() { return now().tm_mon; }        // 0..11
inline uint16_t year() { return now().tm_year + 1900; }
inline uint8_t weekDay() { return now().tm_wday; }     // 0 = domingo

}  // namespace timeservice
