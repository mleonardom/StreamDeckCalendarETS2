// Tactil capacitivo FT6336U, por el bus I2C compartido.
//
// La INTERFAZ es la misma que la del lector XPT2046 de MultyDeskETS2
// (poll() -> Sample{Down/Move/Up, x, y}), para que ScreenMain y Dashboard no
// se enteren del cambio de hardware. Lo que desaparece es la calibracion: un
// capacitivo devuelve pixeles del panel directamente.
//
// No bloquea: cuando la pata INT dice que no hay dedo (y ya se habia levantado)
// poll() vuelve sin tocar el bus. Con dedo, una lectura de 5 registros a
// 400 kHz son ~0,2 ms.
#pragma once

#include <Arduino.h>

namespace touch {

enum class Event : uint8_t { None, Down, Move, Up };

struct Sample {
  Event event = Event::None;
  int16_t x = 0;
  int16_t y = 0;
};

// Requiere i2c::begin() antes. Devuelve false si el FT6336U no responde.
bool begin();

// Llamar desde el bucle de UI. No bloquea nunca.
Sample poll();

bool isDown();

// Imprime por serie cada toque, crudo y convertido. Para comprobar la
// orientacion en la placa.
void setTrace(bool on);

// Diagnostico: durante `ms` imprime cada 100 ms el nivel de INT y los registros
// crudos 0x00-0x06, mas el chip id. Bloquea; solo para la orden 'x' por serie.
void dump(uint32_t ms);

// Milisegundos entre sondeos.
constexpr uint32_t kPollIntervalMs = 15;

}  // namespace touch
