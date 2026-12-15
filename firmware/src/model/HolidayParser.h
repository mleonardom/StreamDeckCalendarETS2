// Convierte el payload MQTT de un pais a la forma compacta de HolidayStore.
//
// Corre en la tarea de red: ArduinoJson nunca cruza a la tarea de UI, solo el
// struct ya colapsado.
#pragma once

#include <ArduinoJson.h>

#include "model/HolidayStore.h"

namespace holidays {

// Devuelve false y deja `out` intacto si el payload no es utilizable. La regla
// es no blanquear nunca el calendario por un mensaje malo.
bool parse(const uint8_t* payload, size_t length, CountryHolidays& out);

}  // namespace holidays
