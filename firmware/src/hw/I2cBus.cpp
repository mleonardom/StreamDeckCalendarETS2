#include "hw/I2cBus.h"

#include "Pins.h"

namespace i2c {
namespace {

SemaphoreHandle_t g_mutex = nullptr;
bool g_started = false;

const char* knownName(uint8_t addr) {
  switch (addr) {
    case 0x18: return "ES8311 (codec)";
    case 0x20: case 0x21: case 0x22: case 0x23:
    case 0x24: case 0x25: case 0x26: return "PCF8574 / MCP23017";
    case 0x27: return "PCF8574 (mochila LCD)";
    case 0x38: return "FT6336U (tactil)";
    case 0x3F: return "PCF8574A (mochila LCD)";
    case 0x40: return "HTU21D";
    default: return "?";
  }
}

}  // namespace

void begin() {
  if (g_started) return;
  // Recursivo: un driver puede llamar a writeReg() con el lock ya tomado.
  g_mutex = xSemaphoreCreateRecursiveMutex();
  Wire.begin(pins::kI2cSda, pins::kI2cScl, kFrequency);
  // Un dispositivo colgado no debe congelar la interfaz: 20 ms de tope.
  Wire.setTimeOut(20);
  g_started = true;
}

TwoWire& wire() { return Wire; }

Lock::Lock() {
  if (g_mutex != nullptr) xSemaphoreTakeRecursive(g_mutex, portMAX_DELAY);
}

Lock::~Lock() {
  if (g_mutex != nullptr) xSemaphoreGiveRecursive(g_mutex);
}

bool probe(uint8_t addr) {
  Lock lock;
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

bool writeReg(uint8_t addr, uint8_t reg, uint8_t value) {
  Lock lock;
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool readRegs(uint8_t addr, uint8_t reg, uint8_t* out, size_t len) {
  Lock lock;
  Wire.beginTransmission(addr);
  Wire.write(reg);
  // Repeated start: el FT6336U pierde el puntero de registro con un STOP.
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(addr, uint8_t(len)) != len) return false;
  for (size_t i = 0; i < len; ++i) out[i] = Wire.read();
  return true;
}

void scan() {
  uint8_t found = 0;
  for (uint8_t addr = 0x08; addr < 0x78; ++addr) {
    if (!probe(addr)) continue;
    Serial.printf("[i2c] 0x%02X  %s\n", addr, knownName(addr));
    ++found;
  }
  Serial.printf("[i2c] %u dispositivo(s) en el bus\n", found);
}

}  // namespace i2c
