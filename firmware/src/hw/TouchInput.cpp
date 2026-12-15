#include "hw/TouchInput.h"

#include "Layout.h"
#include "Pins.h"
#include "core/Display.h"
#include "hw/I2cBus.h"

namespace touch {
namespace {

constexpr uint8_t kAddr = 0x38;

// Registros del FT6336U (hoja de datos v1.1).
constexpr uint8_t kRegTdStatus = 0x02;  // nibble bajo: numero de dedos
constexpr uint8_t kRegGMode = 0xA4;     // 0 = INT a nivel, 1 = pulsos (defecto)
constexpr uint8_t kRegChipId = 0xA3;    // 0x64 en el FT6336U

// Coordenadas nativas del tactil: el panel en vertical, 320 x 480.
constexpr int16_t kNativeW = 320;
constexpr int16_t kNativeH = 480;

// Paso de coordenadas nativas (vertical, 320x480) a la rotacion de la
// pantalla. Las dos apaisadas intercambian ejes; la 1 es la 3 girada 180
// grados, asi que invierte el eje contrario. VERIFICADO en la placa con la
// rotacion 1 (15-dic-2026): las flechas del calendario responden donde se
// tocan. Si algun dia sale reflejado, se corrige aqui, no en los widgets.
constexpr bool kSwapXY = (display::kRotation & 1) != 0;
constexpr bool kInvertX = display::kRotation == 3;  // X de PANTALLA, tras el cambio
constexpr bool kInvertY = display::kRotation == 1;

// Muestras seguidas sin dedo para aceptar que se levanto. A 15 ms por sondeo,
// 30 ms: filtra los huecos de un dedo que roza el borde.
constexpr uint8_t kUpDebounce = 2;
constexpr int16_t kMoveThreshold = 4;

bool g_present = false;
bool g_trace = false;
bool g_down = false;
uint8_t g_upCount = 0;
int16_t g_x = 0, g_y = 0;

void convert(uint16_t rx, uint16_t ry, int16_t* outX, int16_t* outY) {
  int32_t x = rx, y = ry;
  if (kSwapXY) {
    const int32_t t = x;
    x = y;
    y = t;
  }
  const int32_t w = kSwapXY ? kNativeH : kNativeW;
  const int32_t h = kSwapXY ? kNativeW : kNativeH;
  if (kInvertX) x = w - 1 - x;
  if (kInvertY) y = h - 1 - y;

  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x >= layout::kScreenW) x = layout::kScreenW - 1;
  if (y >= layout::kScreenH) y = layout::kScreenH - 1;
  *outX = int16_t(x);
  *outY = int16_t(y);
}

// Lee el primer punto. Devuelve false si no hay dedo o el bus falla.
bool readPoint(uint16_t* rx, uint16_t* ry) {
  uint8_t buf[5];
  if (!i2c::readRegs(kAddr, kRegTdStatus, buf, sizeof(buf))) return false;
  const uint8_t touches = buf[0] & 0x0F;
  if (touches == 0 || touches > 2) return false;  // >2 = lectura basura
  *rx = (uint16_t(buf[1] & 0x0F) << 8) | buf[2];
  *ry = (uint16_t(buf[3] & 0x0F) << 8) | buf[4];
  return true;
}

}  // namespace

bool begin() {
  pinMode(pins::kTouchInt, INPUT_PULLUP);
  pinMode(pins::kTouchRst, OUTPUT);
  digitalWrite(pins::kTouchRst, LOW);
  delay(10);
  digitalWrite(pins::kTouchRst, HIGH);
  // La hoja pide ~300 ms tras el reset antes de hablarle por I2C. En la
  // practica responde antes; se espera menos y se reintenta.
  for (uint8_t i = 0; i < 10 && !g_present; ++i) {
    delay(30);
    g_present = i2c::probe(kAddr);
  }
  if (!g_present) {
    Serial.println("[touch] FT6336U no responde en 0x38");
    return false;
  }

  // MEDIDO: el chip contesta a la direccion bastante antes de estar listo. Un
  // registro leido nada mas responder da 0x00, y una escritura en ese momento
  // se pierde. Se espera a que el chip id lea 0x64 (hasta ~500 ms).
  uint8_t id = 0;
  for (uint8_t i = 0; i < 25; ++i) {
    if (i2c::readRegs(kAddr, kRegChipId, &id, 1) && id == 0x64) break;
    delay(20);
  }
  Serial.printf("[touch] FT6336U listo (chip id 0x%02X%s)\n", id,
                id == 0x64 ? "" : ", NO es el esperado 0x64");
  return true;
}

bool isDown() { return g_down; }

void setTrace(bool on) { g_trace = on; }

void dump(uint32_t ms) {
  uint8_t id = 0, mode = 0;
  const bool okId = i2c::readRegs(kAddr, kRegChipId, &id, 1);
  const bool okMode = i2c::readRegs(kAddr, kRegGMode, &mode, 1);
  Serial.printf("[touch] presente=%d chip id 0x%02X (%s) | g_mode 0x%02X (%s)\n", g_present, id,
                okId ? "ok" : "FALLO", mode, okMode ? "ok" : "FALLO");
  for (uint32_t t0 = millis(); millis() - t0 < ms;) {
    uint8_t r[7] = {0};
    const bool ok = i2c::readRegs(kAddr, 0x00, r, sizeof(r));
    Serial.printf("[touch] INT=%d lectura=%s | %02X %02X [%02X] %02X %02X %02X %02X\n",
                  digitalRead(pins::kTouchInt), ok ? "ok" : "FALLO", r[0], r[1], r[2], r[3], r[4],
                  r[5], r[6]);
    delay(100);
  }
}

Sample poll() {
  Sample out;
  if (!g_present) return out;

  // Se lee SIEMPRE, sin mirar la pata INT. MEDIDO en la placa: el FT6336U
  // arranca en modo "disparo" (G_MODE 0x01), donde INT solo da pulsos cortos,
  // y en un sondeo cada 15 ms se lee practicamente siempre en ALTO. Fiarse de
  // ella dejaba el tactil muerto. Una lectura cuesta ~0,2 ms a 400 kHz.
  uint16_t rx = 0, ry = 0;
  const bool contact = readPoint(&rx, &ry);

  if (!contact) {
    if (!g_down) return out;
    if (++g_upCount < kUpDebounce) return out;
    g_down = false;
    out.event = Event::Up;
    out.x = g_x;  // ultima posicion valida
    out.y = g_y;
    return out;
  }

  g_upCount = 0;
  int16_t x = 0, y = 0;
  convert(rx, ry, &x, &y);

  if (g_trace && !g_down) Serial.printf("[touch] crudo %u,%u -> %d,%d\n", rx, ry, x, y);

  if (!g_down) {
    // Un capacitivo no rebota al apoyar: el primer contacto ya es el bueno.
    g_down = true;
    g_x = x;
    g_y = y;
    out.event = Event::Down;
    out.x = x;
    out.y = y;
    return out;
  }

  if (abs(x - g_x) >= kMoveThreshold || abs(y - g_y) >= kMoveThreshold) {
    g_x = x;
    g_y = y;
    out.event = Event::Move;
    out.x = x;
    out.y = y;
  }
  return out;
}

}  // namespace touch
