// Festivos de 3 paises recibidos por MQTT. Es la funcionalidad mas importante
// del dispositivo.
//
// Formato real del payload (capturado del broker, ver test/fixtures/):
//   {"label":"Colombia","color":"58793","holidays":{
//      "2025":[[1,6],[],[24],[17,18],...12 arrays...],
//      "2026":[[1,12],[],[23],[2,3],...]}}
// Ojo: "color" llega como STRING, no como numero, y solo vienen 2 anos.
//
// El proyecto anterior guardaba el JsonDocument entero vivo y, por cada celda
// del calendario, hacia una travesia de ArduinoJson con un String(year) en el
// heap -- tres veces por celda, 42 celdas. Aqui el payload se colapsa al
// recibirlo a una mascara de bits (un bit por dia), asi que consultar un festivo
// es un test de bit.
#pragma once

#include <Arduino.h>

namespace holidays {

constexpr uint8_t kCountries = 3;
constexpr uint8_t kMaxYears = 3;
constexpr size_t kLabelLen = 20;

struct YearMask {
  uint16_t year;
  uint32_t months[12];  // bit (dia-1)
};

struct CountryHolidays {
  char label[kLabelLen];
  uint16_t color;
  uint8_t yearCount;
  YearMask years[kMaxYears];
  bool valid;
};

// Consulta principal. month es 0..11, day es 1..31.
bool isHoliday(uint8_t country, uint16_t year, uint8_t month, uint8_t day);

const CountryHolidays& country(uint8_t index);
bool hasData(uint8_t index);

// Sustituye los datos de un pais. Devuelve true si algo cambio de verdad
// (para no marcar dirty sin motivo).
bool set(uint8_t index, const CountryHolidays& data);

// Persistencia en NVS. Sin esto, tras un reinicio el calendario se queda sin
// festivos hasta que el broker reenvie los retenidos -- y si el broker esta
// caido, nunca. load() se llama ANTES del primer pintado.
void load();
void save();

}  // namespace holidays
