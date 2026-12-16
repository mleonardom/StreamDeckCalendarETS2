#include "hw/Encoders.h"

#include "Pins.h"
#include "hw/I2cBus.h"

namespace encoders {
namespace {

// Bits del puerto para cada encoder: CLK, DT, SW.
struct PinMap {
  uint8_t clk, dt, sw;
};
// El encoder 1 (volumen) esta en P4-P6 y el 2 en P0-P2: al soldarlos en la
// carcasa quedaron cruzados respecto al protoboard, y se corrigio aqui (16-dic-2026).
constexpr PinMap kPins[kCount] = {{4, 5, 6}, {0, 1, 2}};

// Si un encoder gira al reves de lo esperado (horario = +1), se invierte aqui.
constexpr bool kInvert[kCount] = {false, false};

// Rebote del pulsador: tras aceptar un cambio se ignoran los siguientes
// durante este tiempo.
constexpr uint32_t kSwLockoutMs = 30;

// Sin interrupcion, se lee igualmente cada tanto (red de seguridad).
constexpr uint32_t kIdlePollMs = 20;

// Tabla de cuadratura: indice = (estado anterior << 2) | estado actual, con
// estado = (CLK << 1) | DT. Las transiciones imposibles (rebote o una lectura
// perdida) valen 0 y no mueven nada.
constexpr int8_t kQuad[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

struct EncState {
  uint8_t quad = 0b11;  // en reposo el KY-040 tiene CLK y DT altos
  int8_t acc = 0;
  bool swDown = false;
  uint32_t swChangedAt = 0;
  int32_t position = 0;  // solo diagnostico
};

uint8_t g_addr = 0;
uint8_t g_lastPort = 0xFF;
EncState g_enc[kCount];
QueueHandle_t g_queue = nullptr;
TaskHandle_t g_task = nullptr;
volatile uint32_t g_irqCount = 0;
uint32_t g_readCount = 0;

bool readPort(uint8_t* out) {
  i2c::Lock lock;
  TwoWire& w = i2c::wire();
  if (w.requestFrom(g_addr, uint8_t(1)) != 1) return false;
  *out = uint8_t(w.read());
  return true;
}

bool writePort(uint8_t value) {
  i2c::Lock lock;
  TwoWire& w = i2c::wire();
  w.beginTransmission(g_addr);
  w.write(value);
  return w.endTransmission() == 0;
}

void push(const Event& ev) { xQueueSend(g_queue, &ev, 0); }

void process(uint8_t port, uint32_t now) {
  for (uint8_t i = 0; i < kCount; ++i) {
    const PinMap& p = kPins[i];
    EncState& e = g_enc[i];

    // Giro.
    const uint8_t cur = uint8_t((((port >> p.clk) & 1) << 1) | ((port >> p.dt) & 1));
    if (cur != e.quad) {
      e.acc += kQuad[(e.quad << 2) | cur];
      e.quad = cur;
      // Un paso por "clic": el KY-040 da un ciclo completo (4 transiciones)
      // entre muesca y muesca y reposa en 11. Se emite al llegar a la muesca
      // con al menos media vuelta del ciclo acumulada, para tolerar alguna
      // transicion perdida a giro rapido.
      if (cur == 0b11) {
        if (e.acc >= 2 || e.acc <= -2) {
          int8_t step = e.acc > 0 ? 1 : -1;
          if (kInvert[i]) step = -step;
          e.position += step;
          push({i, step, false, false});
        }
        e.acc = 0;
      }
    }

    // Pulsador (activo bajo).
    const bool down = ((port >> p.sw) & 1) == 0;
    if (down != e.swDown && now - e.swChangedAt >= kSwLockoutMs) {
      e.swDown = down;
      e.swChangedAt = now;
      push({i, 0, down, !down});
    }
  }
}

void IRAM_ATTR onInt() {
  ++g_irqCount;
  BaseType_t woken = pdFALSE;
  vTaskNotifyGiveFromISR(g_task, &woken);
  if (woken) portYIELD_FROM_ISR();
}

void task(void*) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(kIdlePollMs));
    // Se lee mientras /INT siga bajo: un cambio que llegue durante la lectura
    // vuelve a bajarlo y no debe quedarse sin atender.
    for (uint8_t n = 0; n < 4; ++n) {
      uint8_t port;
      if (!readPort(&port)) break;
      ++g_readCount;
      if (port != g_lastPort) {
        g_lastPort = port;
        process(port, millis());
      }
      if (digitalRead(pins::kExpanderInt) == HIGH) break;
    }
  }
}

}  // namespace

bool begin() {
  // 0x27 es la mochila normal (A0-A2 a 1). Se prueban las demas direcciones del
  // PCF8574 por si tiene puentes. La variante A (0x38-0x3F) NO se busca: 0x38
  // es el tactil.
  for (uint8_t a : {uint8_t(0x27), uint8_t(0x26), uint8_t(0x25), uint8_t(0x24),
                    uint8_t(0x23), uint8_t(0x22), uint8_t(0x21), uint8_t(0x20)}) {
    if (i2c::probe(a)) {
      g_addr = a;
      break;
    }
  }
  if (g_addr == 0) {
    Serial.println("[enc] PCF8574 no encontrado: sin encoders");
    return false;
  }

  // Todo a 1: todos los pines como entradas con pull-up debil.
  writePort(0xFF);
  uint8_t port = 0xFF;
  readPort(&port);
  g_lastPort = port;
  for (uint8_t i = 0; i < kCount; ++i) {
    g_enc[i].quad = uint8_t((((port >> kPins[i].clk) & 1) << 1) | ((port >> kPins[i].dt) & 1));
    g_enc[i].swDown = ((port >> kPins[i].sw) & 1) == 0;
  }

  g_queue = xQueueCreate(32, sizeof(Event));
  xTaskCreatePinnedToCore(task, "enc", 3072, nullptr, 2, &g_task, 1);

  pinMode(pins::kExpanderInt, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(pins::kExpanderInt), onInt, FALLING);

  Serial.printf("[enc] PCF8574 en 0x%02X, puerto 0x%02X, /INT GPIO%u=%d\n", g_addr, port,
                pins::kExpanderInt, digitalRead(pins::kExpanderInt));
  return true;
}

bool poll(Event* out) {
  if (g_queue == nullptr) return false;
  return xQueueReceive(g_queue, out, 0) == pdTRUE;
}

void dump() {
  Serial.printf("[enc] puerto 0x%02X | /INT=%d | interrupciones %u | lecturas %u\n", g_lastPort,
                digitalRead(pins::kExpanderInt), g_irqCount, g_readCount);
  for (uint8_t i = 0; i < kCount; ++i) {
    Serial.printf("[enc]   %u: posicion %ld, pulsador %s\n", i, long(g_enc[i].position),
                  g_enc[i].swDown ? "PULSADO" : "suelto");
  }
}

}  // namespace encoders
