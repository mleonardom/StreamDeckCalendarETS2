// El bus I2C compartido de la placa (GPIO16 SDA / GPIO15 SCL).
//
// En MultyDeskETS2 el HTU21D tenia un bus para el solo. Aqui el bus lo
// comparten el tactil y el expansor de los encoders, que se leen desde el
// core 1, con el HTU21D, que se lee desde la tarea de red del core 0, y con el
// codec de audio. TwoWire NO es seguro entre tareas: dos transacciones
// entrelazadas corrompen las dos. Toda transaccion va dentro de un i2c::Lock.
//
//     {
//       i2c::Lock lock;
//       i2c::wire().beginTransmission(addr); ...
//     }
#pragma once

#include <Arduino.h>
#include <Wire.h>

namespace i2c {

// 400 kHz: lo aguantan los cuatro (FT6336U, ES8311, HTU21D, PCF8574) y deja
// las lecturas del tactil en ~0,2 ms.
constexpr uint32_t kFrequency = 400000;

void begin();
TwoWire& wire();

// Lista por serie lo que responde en el bus. Diagnostico de arranque.
void scan();

// Ayudas para los drivers de registro de 8 bits. Toman el lock ellas mismas.
bool writeReg(uint8_t addr, uint8_t reg, uint8_t value);
bool readRegs(uint8_t addr, uint8_t reg, uint8_t* out, size_t len);
bool probe(uint8_t addr);

class Lock {
 public:
  Lock();
  ~Lock();
  Lock(const Lock&) = delete;
  Lock& operator=(const Lock&) = delete;
};

}  // namespace i2c
