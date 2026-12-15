// Las tres presentaciones del tablero.
//
// Todas llevan practicamente la misma informacion; lo que cambia es el diseno.
// Comparten las dos franjas (navegacion arriba, testigos abajo) y se
// diferencian en el cuerpo.
#pragma once

#include <Arduino.h>

#include "core/Canvas.h"
#include "ui/DashView.h"

namespace pages {

constexpr uint8_t kCount = 3;

enum : uint8_t {
  kGauges = 0,   // arco segmentado de velocidad
  kDigital = 1,  // cifra gigante
  kTrip = 2,     // navegacion protagonista
};

const char* name(uint8_t page);

// Pinta las zonas pedidas de la pagina indicada.
void render(uint8_t page, Canvas& c, const DashView& v, uint32_t zones);

// Zonas que hay que repintar cuando el estado pasa de `prev` a `cur`.
uint32_t diff(uint8_t page, const Ets2State& prev, const Ets2State& cur);

}  // namespace pages
