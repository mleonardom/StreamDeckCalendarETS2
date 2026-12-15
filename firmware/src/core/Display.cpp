#include "core/Display.h"

namespace {

constexpr uint8_t kLedcChannel = 0;
constexpr uint32_t kLedcFreq = 5000;
constexpr uint8_t kLedcBits = 12;
constexpr uint32_t kDutyMax = (1u << kLedcBits) - 1;

// TFT_BACKLIGHT_ON dice con que nivel se enciende el LED. En esta placa es
// HIGH, pero se respeta el define por si cambia el hardware.
#if TFT_BACKLIGHT_ON == HIGH
constexpr bool kInverted = false;
#else
constexpr bool kInverted = true;
#endif

}  // namespace

namespace {

// Secuencia propia del panel IPS de la ES3C40P, de LCDWIKI
// (https://www.lcdwiki.com/res/ES3C40P/ST7796_Init.txt). Sus demos la meten
// sustituyendo el ST7796_Init.h de TFT_eSPI; aqui se manda DESPUES de
// tft.init(), para no tocar la libreria. Se omiten MADCTL (0x36), que lo pone
// setRotation(), y el sleep-out/display-on, que ya hizo init().
//
// Formato: comando, numero de datos, datos...
const uint8_t kPanelInit[] PROGMEM = {
    0xF0, 1, 0xC3,  // desbloquea los registros extendidos
    0xF0, 1, 0x96,
    0x3A, 1, 0x05,  // RGB565
    0xB0, 1, 0x80,
    0xB6, 2, 0x00, 0x02,
    0xB5, 4, 0x02, 0x03, 0x00, 0x04,
    0xB1, 2, 0x80, 0x10,
    0xB4, 1, 0x00,
    0xB7, 1, 0xC6,
    0xC5, 1, 0x1C,  // VCOM
    0xE4, 1, 0x31,
    0xE8, 8, 0x40, 0x8A, 0x00, 0x00, 0x29, 0x19, 0xA5, 0x33,
    0xC2, 0,
    0xA7, 0,
    // La gamma (E0/E1) va aparte, en kGammas: se puede cambiar en caliente.
    0x21, 0,        // inversion: es IPS
    0xF0, 1, 0x3C,  // vuelve a bloquear
    0xF0, 1, 0x69,
    0x13, 0,        // modo normal
};

// Curvas de gamma (E0 positiva, E1 negativa). La orden 'g' de serie las
// alterna en caliente.
//
// ELEGIDA la de TFT_eSPI (15-dic-2026, mirando el panel): con la de LCDWIKI los
// grises medios salian muy oscuros (#C8D0D0 se veia como un #707070) y los
// botones de escena y el tema oscuro perdian legibilidad.
struct Gamma {
  const char* name;
  uint8_t pos[14];
  uint8_t neg[14];
};
const Gamma kGammas[] = {
    {"LCDWIKI",
     {0xF0, 0x09, 0x13, 0x12, 0x12, 0x2B, 0x3C, 0x44, 0x4B, 0x1B, 0x18, 0x17, 0x1D, 0x21},
     {0xF0, 0x09, 0x13, 0x0C, 0x0D, 0x27, 0x3B, 0x44, 0x4D, 0x0B, 0x17, 0x17, 0x1D, 0x21}},
    {"TFT_eSPI",
     {0xF0, 0x09, 0x0B, 0x06, 0x04, 0x15, 0x2F, 0x54, 0x42, 0x3C, 0x17, 0x14, 0x18, 0x1B},
     {0xE0, 0x09, 0x0B, 0x06, 0x04, 0x03, 0x2B, 0x43, 0x42, 0x3B, 0x16, 0x14, 0x17, 0x1B}},
};
constexpr uint8_t kGammaCount = sizeof(kGammas) / sizeof(kGammas[0]);
uint8_t g_gamma = 1;  // TFT_eSPI

void sendPanelInit() {
  size_t i = 0;
  while (i < sizeof(kPanelInit)) {
    const uint8_t cmd = pgm_read_byte(&kPanelInit[i++]);
    const uint8_t n = pgm_read_byte(&kPanelInit[i++]);
    display::tft.writecommand(cmd);
    for (uint8_t k = 0; k < n; ++k) display::tft.writedata(pgm_read_byte(&kPanelInit[i++]));
  }
}

}  // namespace

namespace display {

TFT_eSPI tft = TFT_eSPI();

uint8_t gammaCount() { return kGammaCount; }
uint8_t gamma() { return g_gamma; }
const char* gammaName(uint8_t i) { return kGammas[i % kGammaCount].name; }

void setGamma(uint8_t i) {
  g_gamma = i % kGammaCount;
  const Gamma& g = kGammas[g_gamma];
  tft.writecommand(0xF0);  // los registros de gamma son de la zona extendida
  tft.writedata(0xC3);
  tft.writecommand(0xF0);
  tft.writedata(0x96);
  tft.writecommand(0xE0);
  for (uint8_t b : g.pos) tft.writedata(b);
  tft.writecommand(0xE1);
  for (uint8_t b : g.neg) tft.writedata(b);
  tft.writecommand(0xF0);
  tft.writedata(0x3C);
  tft.writecommand(0xF0);
  tft.writedata(0x69);
}

void begin() {
  tft.init();
  sendPanelInit();
  setGamma(g_gamma);
  // 480x320 apaisado (ver kRotation). VERIFICADO en la placa: la imagen no
  // sale reflejada y los colores son correctos (BGR + inversion). Si un panel
  // distinto saliera espejado, se corrige con PANEL_MADCTL, no en la libreria.
  tft.setRotation(kRotation);
#ifdef PANEL_MADCTL
  tft.writecommand(0x36);
  tft.writedata(PANEL_MADCTL);
#endif
  tft.fillScreen(TFT_BLACK);
}

}  // namespace display

uint8_t Backlight::_current = 0;
uint8_t Backlight::_target = 0;
uint8_t Backlight::_rampStart = 0;
uint32_t Backlight::_rampStartMs = 0;
uint16_t Backlight::_rampMs = 0;

void Backlight::begin(uint8_t startPercent) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(TFT_BL, kLedcFreq, kLedcBits);
#else
  ledcSetup(kLedcChannel, kLedcFreq, kLedcBits);
  ledcAttachPin(TFT_BL, kLedcChannel);
#endif
  set(startPercent);
}

void Backlight::_apply(uint8_t percent) {
  if (percent > 100) percent = 100;
  // El porcentaje es BRILLO PERCIBIDO, no ciclo de trabajo. El ojo ve la luz
  // en escala casi logaritmica: con PWM lineal, del 74% al 24% apenas se nota
  // el cambio (medido en la placa). Con la curva cuadratica el 74% queda en un
  // 55% de PWM y el 24% en un 6%, y la diferencia salta a la vista.
  const float f = percent / 100.0f;
  uint32_t duty = static_cast<uint32_t>(kDutyMax * f * f + 0.5f);
  if (percent > 0 && duty == 0) duty = 1;
  if (kInverted) duty = kDutyMax - duty;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(TFT_BL, duty);
#else
  ledcWrite(kLedcChannel, duty);
#endif
}

void Backlight::set(uint8_t percent) {
  if (percent > 100) percent = 100;
  _current = percent;
  _target = percent;
  _rampMs = 0;
  _apply(percent);
}

void Backlight::fadeTo(uint8_t percent, uint16_t durationMs) {
  if (percent > 100) percent = 100;
  if (percent == _target) return;
  if (durationMs == 0) {
    set(percent);
    return;
  }
  _rampStart = _current;
  _target = percent;
  _rampStartMs = millis();
  _rampMs = durationMs;
}

bool Backlight::tick() {
  if (_rampMs == 0 || _current == _target) return false;

  uint32_t elapsed = millis() - _rampStartMs;
  if (elapsed >= _rampMs) {
    _current = _target;
    _rampMs = 0;
    _apply(_current);
    return false;
  }

  int32_t span = static_cast<int32_t>(_target) - static_cast<int32_t>(_rampStart);
  _current = static_cast<uint8_t>(_rampStart + (span * static_cast<int32_t>(elapsed)) /
                                                   static_cast<int32_t>(_rampMs));
  _apply(_current);
  return true;
}
