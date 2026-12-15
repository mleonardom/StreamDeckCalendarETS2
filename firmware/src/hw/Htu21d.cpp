#include "hw/Htu21d.h"

#include "hw/I2cBus.h"

namespace {

constexpr uint8_t kAddress = 0x40;
constexpr uint8_t kCmdTempNoHold = 0xF3;
constexpr uint8_t kCmdHumNoHold = 0xF5;
constexpr uint8_t kCmdSoftReset = 0xFE;

// Tiempos maximos de conversion a 14/12 bits, segun la hoja de datos.
constexpr uint32_t kTempConversionMs = 55;
constexpr uint32_t kHumConversionMs = 20;

bool sendCommand(uint8_t command) {
  i2c::Lock lock;
  TwoWire& w = i2c::wire();
  w.beginTransmission(kAddress);
  w.write(command);
  return w.endTransmission() == 0;
}

}  // namespace

bool Htu21d::begin() {
  if (!sendCommand(kCmdSoftReset)) {
    _present = false;
    Serial.println("[htu] sensor no encontrado");
    return false;
  }
  delay(15);  // tiempo de arranque tras el reset

  _present = true;
  Serial.println("[htu] sensor listo");
  return true;
}

bool Htu21d::_measure(uint8_t command, uint16_t* raw) {
  if (!sendCommand(command)) return false;

  // Modo "no hold": el sensor suelta el bus mientras convierte, asi que la
  // espera va sin lock y el tactil sigue leyendose.
  delay(command == kCmdTempNoHold ? kTempConversionMs : kHumConversionMs);

  i2c::Lock lock;
  TwoWire& w = i2c::wire();
  if (w.requestFrom(uint8_t(kAddress), uint8_t(3)) != 3) return false;

  const uint8_t msb = w.read();
  const uint8_t lsb = w.read();
  w.read();  // checksum, no se valida

  *raw = (uint16_t(msb) << 8) | (lsb & 0xFC);  // los 2 bits bajos son estado
  return true;
}

bool Htu21d::read(float* temperature, float* humidity) {
  if (!_present) return false;

  uint16_t rawT = 0, rawH = 0;
  if (!_measure(kCmdTempNoHold, &rawT)) return false;
  if (!_measure(kCmdHumNoHold, &rawH)) return false;

  *temperature = -46.85f + 175.72f * float(rawT) / 65536.0f;
  *humidity = -6.0f + 125.0f * float(rawH) / 65536.0f;

  if (*humidity < 0.0f) *humidity = 0.0f;
  if (*humidity > 100.0f) *humidity = 100.0f;
  return true;
}
