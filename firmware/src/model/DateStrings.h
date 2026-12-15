// Nombres de dias y meses en espanol.
//
// Portado de DeskScreenP/src/DateStringParser.h, cambiando los arrays de String
// (que reservan en heap en el arranque) por literales en flash. Los acentos van
// en UTF-8; decodeUTF8() de TFT_eSPI los mapea a los codepoints Latin-1 que las
// fuentes .vlw traen (a-acute 0xE1, e-acute 0xE9, etc.).
#pragma once

#include <Arduino.h>

namespace datestr {

// day: 0 = domingo
const char* weekDay(uint8_t day);
const char* weekDay3(uint8_t day);

// month: 0 = enero
const char* month(uint8_t month);
const char* monthShort(uint8_t month);

// El nombre de dia mas ancho, para dimensionar la region sin medir los 7.
constexpr const char* kWidestWeekDay = "Miércoles";

}  // namespace datestr
