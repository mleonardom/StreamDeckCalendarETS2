// Driver minimo del HTU21D.
//
// Sustituye a la libreria de Adafruit, cuyos readTemperature()/readHumidity()
// llevan un delay(50) cada uno. Vive en la tarea de red, donde bloquear no
// afecta a la pantalla.
//
// Va en el bus I2C COMPARTIDO (hw/I2cBus). Las esperas de conversion se hacen
// FUERA del lock: retener el bus 55 ms dejaria al tactil sin leer tres sondeos.
#pragma once

#include <Arduino.h>

class Htu21d {
 public:
  // Requiere i2c::begin() antes.
  bool begin();
  bool read(float* temperature, float* humidity);
  bool present() const { return _present; }

 private:
  bool _measure(uint8_t command, uint16_t* raw);

  bool _present = false;
};
