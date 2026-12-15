// Dos encoders KY-040 a traves del PCF8574 de una mochila de LCD I2C (0x27).
//
//   PCF8574  P0 P1 P2 | P3      | P4 P5 P6 | P7
//            CLK DT SW| sin uso | CLK DT SW| libre
//            encoder 0           encoder 1
//
// P3 mueve el transistor del backlight de la mochila: no se usa (ver
// docs/montaje.md). El /INT del chip (pata 13, soldada a mano) va al GPIO21.
//
// Funcionamiento: cualquier cambio en una entrada baja /INT; una tarea propia
// lo recibe, lee el puerto bajo el mutex del bus (eso suelta /INT), decodifica
// la cuadratura y deja eventos en una cola. La UI los recoge con poll(), igual
// que el tactil. Como red de seguridad, la tarea lee tambien cada 20 ms aunque
// no llegue interrupcion: si el cable /INT fallara, los encoders seguirian
// funcionando (peor a giro rapido).
//
// El PCF8574 es "cuasi bidireccional": escribiendo un 1 en un pin, este queda
// como entrada con un pull-up debil (~100 uA). Asi los pulsadores SW funcionan
// aunque el KY-040 no traiga resistencia en SW.
#pragma once

#include <Arduino.h>

namespace encoders {

constexpr uint8_t kCount = 2;

struct Event {
  uint8_t id;     // 0 o 1
  int8_t steps;   // +1 horario, -1 antihorario, 0 si es del pulsador
  bool pressed;   // pulsador: true al pulsar (steps == 0)
  bool released;  // pulsador: true al soltar (steps == 0)
};

// Necesita el bus I2C iniciado. false si el PCF8574 no responde.
bool begin();

// Siguiente evento pendiente, si lo hay. Llamar desde el bucle de UI.
bool poll(Event* out);

// Diagnostico: estado crudo del puerto y contadores.
void dump();

}  // namespace encoders
