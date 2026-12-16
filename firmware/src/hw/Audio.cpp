#include "hw/Audio.h"

#include <driver/i2s.h>
#include <math.h>

#include "Pins.h"
#include "hw/I2cBus.h"

namespace audio {
namespace {

constexpr uint8_t kCodecAddr = 0x18;
constexpr i2s_port_t kPort = I2S_NUM_0;
constexpr uint32_t kRate = 16000;  // de sobra para avisos; MCLK = 256 x 16k = 4,096 MHz

// Bloque de sintesis: 128 tramas estereo = 8 ms. El DMA guarda 4 bloques,
// asi que un clic sale ~30 ms despues del toque.
constexpr size_t kFrames = 128;
constexpr int kDmaBufs = 4;

// El FM8002E tarda en arrancar (carga del condensador de BYPASS): MEDIDO en la
// placa, con 20 ms el primer clic tras un silencio no sonaba. Por eso:
//   - al encenderlo se esperan kAmpStartMs antes del primer sonido, y
//   - se deja encendido kAmpHoldMs tras el ultimo, para que usando la Deck
//     solo el primer toque pague esa espera.
constexpr uint32_t kAmpStartMs = 150;
constexpr uint32_t kAmpHoldMs = 60000;

QueueHandle_t g_queue = nullptr;
int g_dataPin = pins::kI2sDout;
const char* g_initError = "sin iniciar";
uint8_t g_volume = 0;
bool g_ok = false;

// ---------------------------------------------------------------------------
// ES8311
// ---------------------------------------------------------------------------

bool wr(uint8_t reg, uint8_t val) { return i2c::writeReg(kCodecAddr, reg, val); }

uint8_t rd(uint8_t reg) {
  uint8_t v = 0;
  i2c::readRegs(kCodecAddr, reg, &v, 1);
  return v;
}

// Secuencia del driver es8311 de Espressif (esp-adf / esp-bsp), reducida a lo
// que hace falta aqui: esclavo I2S, MCLK externo de 256 x fs, 16 bits, solo
// DAC (el microfono no se usa).
bool codecInit() {
  const uint8_t id1 = rd(0xFD), id2 = rd(0xFE);
  Serial.printf("[audio] ES8311 id %02X%02X %s\n", id1, id2,
                (id1 == 0x83 && id2 == 0x11) ? "ok" : "(inesperado)");
  if (!i2c::probe(kCodecAddr)) return false;

  bool ok = true;
  // Reloj y reset.
  ok &= wr(0x01, 0x30);
  ok &= wr(0x02, 0x00);
  ok &= wr(0x03, 0x10);
  ok &= wr(0x16, 0x24);
  ok &= wr(0x04, 0x10);
  ok &= wr(0x05, 0x00);
  ok &= wr(0x0B, 0x00);
  ok &= wr(0x0C, 0x00);
  ok &= wr(0x10, 0x1F);
  ok &= wr(0x11, 0x7F);
  ok &= wr(0x00, 0x80);  // modo esclavo, encendido
  ok &= wr(0x01, 0x3F);  // relojes encendidos, MCLK del pin
  ok &= wr(0x13, 0x10);
  ok &= wr(0x1B, 0x0A);
  ok &= wr(0x1C, 0x6A);

  // Divisores para MCLK = 256 fs (tabla del driver: 4,096 MHz a 16 kHz). En
  // esclavo BCLK y LRCK vienen del ESP32; estos solo fijan el reloj interno.
  ok &= wr(0x02, 0x00);  // pre_div 1, pre_multi x1
  ok &= wr(0x05, 0x00);  // adc_div 1, dac_div 1
  ok &= wr(0x03, 0x10);  // fs simple, adc_osr
  ok &= wr(0x04, 0x10);  // dac_osr
  ok &= wr(0x07, 0x00);
  ok &= wr(0x08, 0xFF);
  ok &= wr(0x06, 0x03);

  // Formato: I2S Philips, 16 bits, en las dos direcciones.
  ok &= wr(0x09, 0x0C);
  ok &= wr(0x0A, 0x0C);

  // Arranque del DAC (es8311_start en modo DAC).
  ok &= wr(0x17, 0xBF);
  ok &= wr(0x0E, 0x02);
  ok &= wr(0x12, 0x00);
  ok &= wr(0x14, 0x1A);
  ok &= wr(0x0D, 0x01);
  ok &= wr(0x15, 0x40);
  ok &= wr(0x37, 0x08);  // rampa suave del DAC
  ok &= wr(0x45, 0x00);
  ok &= wr(0x31, 0x00);  // DAC sin silenciar
  return ok;
}

// Volumen del DAC: 0xBF = 0 dB, 0,5 dB por paso. El 100% se deja en 0 dB y el
// 1% en -40 dB; en medio, lineal en dB, que es como se percibe.
void codecVolume(uint8_t percent) {
  if (percent == 0) {
    wr(0x32, 0x00);
    return;
  }
  const float db = -40.0f + 40.0f * (percent / 100.0f);
  wr(0x32, uint8_t(0xBF + int(db * 2.0f)));
}

// ---------------------------------------------------------------------------
// I2S
// ---------------------------------------------------------------------------

bool i2sInit() {
  i2s_config_t cfg = {};
  cfg.mode = i2s_mode_t(I2S_MODE_MASTER | I2S_MODE_TX);
  cfg.sample_rate = kRate;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.dma_buf_count = kDmaBufs;
  cfg.dma_buf_len = kFrames;
  cfg.use_apll = false;            // el S3 no tiene APLL
  cfg.tx_desc_auto_clear = true;   // sin datos, el DMA manda ceros (no repite)
  cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
  cfg.bits_per_chan = I2S_BITS_PER_CHAN_16BIT;
  if (i2s_driver_install(kPort, &cfg, 0, nullptr) != ESP_OK) return false;

  i2s_pin_config_t pins = {};
  pins.mck_io_num = pins::kI2sMclk;
  pins.bck_io_num = pins::kI2sBclk;
  pins.ws_io_num = pins::kI2sLrck;
  pins.data_out_num = g_dataPin;
  pins.data_in_num = I2S_PIN_NO_CHANGE;
  return i2s_set_pin(kPort, &pins) == ESP_OK;
}

// ---------------------------------------------------------------------------
// Sintesis
// ---------------------------------------------------------------------------

struct Note {
  uint16_t hz;   // 0 = silencio
  uint16_t ms;
  bool pluck;    // true: ataque seco y caida exponencial; false: tono plano
};

constexpr Note kClick[] = {{2400, 14, true}};
constexpr Note kPage[] = {{880, 45, true}, {1320, 70, true}};
constexpr Note kAlert[] = {{1047, 130, false}, {0, 70, false}, {1047, 130, false},
                           {0, 70, false},     {1568, 260, false}};
constexpr Note kError[] = {{330, 90, false}, {0, 40, false}, {262, 140, false}};
constexpr Note kTest[] = {{523, 160, false}, {587, 160, false}, {659, 160, false},
                          {698, 160, false}, {784, 160, false}, {880, 160, false},
                          {988, 160, false}, {1047, 320, false}};

int16_t g_buf[kFrames * 2];

void writeBlock() {
  size_t written = 0;
  i2s_write(kPort, g_buf, sizeof(g_buf), &written, portMAX_DELAY);
}

void writeSilence(uint32_t ms) {
  memset(g_buf, 0, sizeof(g_buf));
  const uint32_t blocks = (ms * kRate / 1000 + kFrames - 1) / kFrames;
  for (uint32_t i = 0; i < blocks; ++i) writeBlock();
}

void renderNote(const Note& n) {
  const uint32_t total = uint32_t(n.ms) * kRate / 1000;
  const float step = 2.0f * float(M_PI) * n.hz / kRate;
  const uint32_t attack = kRate / 500;  // 2 ms: sin chasquido al empezar
  const uint32_t release = kRate / 200; // 5 ms
  const float tau = total / 4.0f;       // caida del pluck
  // ~-2,5 dBFS: con -8 dBFS sonaba bajo incluso al 100%. El volumen lo da el codec.
  constexpr float kAmp = 24000.0f;

  float phase = 0.0f;
  uint32_t i = 0;
  while (i < total) {
    for (size_t f = 0; f < kFrames; ++f, ++i) {
      float s = 0.0f;
      if (i < total && n.hz != 0) {
        float env = 1.0f;
        if (i < attack) env = float(i) / attack;
        if (n.pluck) {
          env *= expf(-float(i) / tau);
        } else if (total - i < release) {
          env *= float(total - i) / release;
        }
        s = sinf(phase) * env * kAmp;
        phase += step;
        if (phase > 2.0f * float(M_PI)) phase -= 2.0f * float(M_PI);
      }
      g_buf[2 * f] = g_buf[2 * f + 1] = int16_t(s);
    }
    writeBlock();
  }
}

template <size_t N>
void renderNotes(const Note (&notes)[N]) {
  for (const Note& n : notes) renderNote(n);
}

void ampOn() {
  digitalWrite(pins::kAmpEnable, LOW);
  writeSilence(kAmpStartMs);
}

void ampOff() { digitalWrite(pins::kAmpEnable, HIGH); }

void task(void*) {
  bool amp = false;
  uint32_t lastEnd = 0;
  for (;;) {
    Sound s;
    const TickType_t wait = amp ? pdMS_TO_TICKS(100) : portMAX_DELAY;
    if (xQueueReceive(g_queue, &s, wait) == pdTRUE) {
      if (g_volume == 0) continue;
      if (!amp) {
        ampOn();
        amp = true;
      }
      switch (s) {
        case Sound::Click: renderNotes(kClick); break;
        case Sound::Page: renderNotes(kPage); break;
        case Sound::Alert: renderNotes(kAlert); break;
        case Sound::Error: renderNotes(kError); break;
        case Sound::Test: renderNotes(kTest); break;
      }
      writeSilence(20);  // vacia el DMA con ceros detras del ultimo tono
      lastEnd = millis();
    } else if (amp && millis() - lastEnd > kAmpHoldMs) {
      ampOff();
      amp = false;
    }
  }
}

}  // namespace

bool begin(uint8_t volumePercent) {
  pinMode(pins::kAmpEnable, OUTPUT);
  ampOff();

  if (!i2sInit()) {
    g_initError = "fallo del I2S";
    Serial.println("[audio] FALLO al iniciar el I2S");
    return false;
  }
  // El codec se configura con MCLK ya en marcha: el ES8311 lo necesita para
  // que sus registros de reloj surtan efecto.
  if (!codecInit()) {
    g_initError = "el ES8311 no responde";
    Serial.println("[audio] el ES8311 no responde: sin sonido");
    return false;
  }
  setVolume(volumePercent);

  g_queue = xQueueCreate(8, sizeof(Sound));
  // Core 1, como la UI, pero con prioridad mayor: escribir en el I2S bloquea
  // sin gastar CPU, y un clic no debe esperar a que acabe un repintado.
  xTaskCreatePinnedToCore(task, "audio", 4096, nullptr, 3, nullptr, 1);
  g_ok = true;
  g_initError = "";
  Serial.printf("[audio] listo, volumen %u%%\n", g_volume);
  return true;
}

void play(Sound s) {
  if (!g_ok) return;
  xQueueSend(g_queue, &s, 0);  // cola llena: se pierde el sonido, no se espera
}

void setVolume(uint8_t percent) {
  if (percent > 100) percent = 100;
  g_volume = percent;
  codecVolume(percent);
}

uint8_t volume() { return g_volume; }

void dump() {
  Serial.printf("[audio] %s | volumen %u%% | datos por GPIO%d | amplificador GPIO%u=%d (%s)\n",
                g_ok ? "OK" : g_initError, g_volume, g_dataPin, pins::kAmpEnable,
                digitalRead(pins::kAmpEnable),
                digitalRead(pins::kAmpEnable) ? "apagado" : "encendido");
  Serial.print("[audio] ES8311:");
  for (uint8_t r = 0; r <= 0x45; ++r) {
    if (r % 16 == 0) Serial.printf("\n  %02X:", r);
    Serial.printf(" %02X", rd(r));
  }
  Serial.printf("\n  FD/FE/FF: %02X %02X %02X\n", rd(0xFD), rd(0xFE), rd(0xFF));
}

void swapDataPin() {
  g_dataPin = (g_dataPin == pins::kI2sDout) ? pins::kI2sDin : pins::kI2sDout;
  i2s_pin_config_t p = {};
  p.mck_io_num = pins::kI2sMclk;
  p.bck_io_num = pins::kI2sBclk;
  p.ws_io_num = pins::kI2sLrck;
  p.data_out_num = g_dataPin;
  p.data_in_num = I2S_PIN_NO_CHANGE;
  i2s_set_pin(kPort, &p);
  Serial.printf("[audio] datos I2S ahora por GPIO%d\n", g_dataPin);
}

}  // namespace audio
