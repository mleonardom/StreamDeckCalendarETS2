#include "ui/SettingsScreen.h"

#include "Layout.h"
#include "core/Display.h"
#include "core/Fonts.h"
#include "core/Settings.h"
#include "core/Theme.h"
#include "hw/Audio.h"
#include "hw/LightSensor.h"

namespace {

// Geometria (pantalla de 480x320). El sprite no llega a 480 de ancho, asi que
// cada fila se pinta en dos mitades de 240.
constexpr int16_t kW = layout::kScreenW;
constexpr int16_t kHalf = kW / 2;
constexpr int16_t kHeaderH = 52;

// Cada bloque: fila del rotulo (36), deslizador (44) y nota (22).
constexpr int16_t kLabelH = 36, kSliderH = 44, kNoteH = 22;
constexpr int16_t kBrightTop = 58;
constexpr int16_t kVolTop = 170;
constexpr int16_t kFooterY = 284;

constexpr int16_t kMarginX = 24;
constexpr int16_t kTrackX0 = 40, kTrackX1 = kW - 40, kTrackW = kTrackX1 - kTrackX0;
constexpr int16_t kTrackH = 8, kThumbR = 13;

// Boton "Volver" y selector AUTO | MANUAL.
constexpr int16_t kBackX = 12, kBackY = 9, kBackW = 112, kBackH = 34;
constexpr int16_t kSegW = 80, kSegH = 28;
constexpr int16_t kSegX = kW - kMarginX - 2 * kSegW;  // AUTO; MANUAL va a su derecha
constexpr int16_t kHitPad = 10;  // el FT6336U da los toques unos px hacia fuera

constexpr uint32_t kSaveDelayMs = 1500;  // NVS: guardar al parar de girar, no a cada paso

int16_t sliderCy(int16_t top) { return top + kLabelH + kSliderH / 2; }

bool inRect(int16_t x, int16_t y, int16_t rx, int16_t ry, int16_t rw, int16_t rh) {
  return x >= rx - kHitPad && x < rx + rw + kHitPad && y >= ry - kHitPad && y < ry + rh + kHitPad;
}

bool inSlider(int16_t y, int16_t top) {
  // Toda la fila del deslizador mas un margen: con el dedo no se apunta fino.
  return y >= top + kLabelH - 8 && y < top + kLabelH + kSliderH + 12;
}

// Mismo acento que la franja de la Deck: en el tema claro el cian del tema no
// se ve sobre blanco.
struct Accent {
  uint16_t fill;
  uint16_t ink;
};
Accent accent() {
  if (theme::activeId() == ThemeId::Light) return {0x2B76 /* #2F6FB0 */, TFT_WHITE};
  return {theme::active().info, TFT_BLACK};
}

uint8_t clampPct(int v, int lo) { return uint8_t(v < lo ? lo : v > 100 ? 100 : v); }

// Pendiente de guardar en NVS (lo mueven los encoders).
bool g_saveBright = false, g_saveVol = false;
uint32_t g_saveAt = 0;
uint8_t g_dragValue = 0;   // volumen mientras se arrastra
int8_t g_dragGain = 0;     // compensacion mientras se arrastra
uint8_t g_dragPct = 0;     // brillo manual mientras se arrastra

constexpr int8_t kGainMin = LightSensor::kGainMin, kGainMax = LightSensor::kGainMax;
constexpr float gainPos(int8_t g) { return float(g - kGainMin) / float(kGainMax - kGainMin); }

}  // namespace

void SettingsScreen::begin(const Hooks& hooks) {
  _hooks = hooks;
  _dirty = kDirtyAll;
}

void SettingsScreen::redrawAll(Canvas& c) {
  display::tft.fillScreen(theme::active().background);
  _dirty = kDirtyAll;
  tick(c);
}

void SettingsScreen::tick(Canvas& c) {
  // El sensor mueve el brillo aunque no se toque nada: el deslizador lo sigue.
  if (_hooks.brightness &&
      (_hooks.brightness() != _shownBrightness || _hooks.lightGain() != _shownGain ||
       int8_t(_hooks.manual()) != _shownManual)) {
    _dirty |= kDirtyBrightness;
  }

  if ((g_saveBright || g_saveVol) && int32_t(millis() - g_saveAt) >= 0) flush();

  if (_dirty & kDirtyHeader) _renderHeader(c);
  if (_dirty & kDirtyBrightness) _renderBrightness(c);
  if (_dirty & kDirtyVolume) _renderVolume(c);
  if (_dirty & kDirtyFooter) _renderFooter(c);
  _dirty = 0;
}

void SettingsScreen::flush() {
  if (!g_saveBright && !g_saveVol) return;
  if (g_saveBright) {
    if (_hooks.manual()) _hooks.setManualPct(_hooks.manualPct(), true);
    else _hooks.setLightGain(_hooks.lightGain(), true);
  }
  if (g_saveVol) settings::save();
  g_saveBright = g_saveVol = false;
}

// ---------------------------------------------------------------------------
// Entrada
// ---------------------------------------------------------------------------

void SettingsScreen::onTouchDown(int16_t x, int16_t y) {
  if (inRect(x, y, kBackX, kBackY, kBackW, kBackH)) {
    _drag = Drag::Back;
  } else if (inRect(x, y, kSegX, kBrightTop + (kLabelH - kSegH) / 2, kSegW, kSegH)) {
    _drag = Drag::ModeAuto;
  } else if (inRect(x, y, kSegX + kSegW, kBrightTop + (kLabelH - kSegH) / 2, kSegW, kSegH)) {
    _drag = Drag::ModeManual;
  } else if (inSlider(y, kBrightTop)) {
    _drag = Drag::Brightness;
    _dragTo(x, false);
  } else if (inSlider(y, kVolTop)) {
    _drag = Drag::Volume;
    _dragTo(x, false);
  }
}

void SettingsScreen::onTouchMove(int16_t x, int16_t y) {
  (void)y;
  if (_drag == Drag::Brightness || _drag == Drag::Volume) _dragTo(x, false);
}

void SettingsScreen::onTouchUp() {
  const Drag d = _drag;
  _drag = Drag::None;
  switch (d) {
    case Drag::Brightness:
      if (_hooks.manual()) _hooks.setManualPct(g_dragPct, true);
      else _hooks.setLightGain(g_dragGain, true);
      _dirty |= kDirtyBrightness;
      break;
    case Drag::Volume:
      _setVolume(g_dragValue, true);
      audio::play(audio::Sound::Click);  // para oir como suena
      break;
    case Drag::ModeAuto:
    case Drag::ModeManual: {
      const bool manual = d == Drag::ModeManual;
      audio::play(audio::Sound::Click);
      if (manual != _hooks.manual()) _hooks.setManual(manual);
      _dirty |= kDirtyBrightness;
      break;
    }
    case Drag::Back:
      audio::play(audio::Sound::Page);
      flush();
      _hooks.close();
      break;
    case Drag::None:
      break;
  }
}

void SettingsScreen::_dragTo(int16_t x, bool save) {
  float f = float(x - kTrackX0) / float(kTrackW);
  f = f < 0 ? 0 : f > 1 ? 1 : f;
  if (_drag == Drag::Brightness && _hooks.manual()) {
    const uint8_t v = uint8_t(kManualFloor + f * (100 - kManualFloor) + 0.5f);
    if (v != g_dragPct || save) {
      g_dragPct = v;
      _hooks.setManualPct(v, save);
      _dirty |= kDirtyBrightness;
    }
  } else if (_drag == Drag::Brightness) {
    int g = int(lroundf(kGainMin + f * (kGainMax - kGainMin)));
    if (g == 1 || g == -1) g = 0;  // la marca x1 "imanta": volver a fabrica sin afinar
    if (int8_t(g) != g_dragGain || save) {
      g_dragGain = int8_t(g);
      _hooks.setLightGain(g_dragGain, save);
      _dirty |= kDirtyBrightness;
    }
  } else if (_drag == Drag::Volume) {
    const uint8_t v = uint8_t(f * 100 + 0.5f);
    if (v != g_dragValue || save) {
      g_dragValue = v;
      _setVolume(v, save);
    }
  }
}

void SettingsScreen::_setVolume(uint8_t v, bool save) {
  audio::setVolume(v);
  settings::mutableConfig().volume = v;
  if (save) settings::save();
  _dirty |= kDirtyVolume;
}

void SettingsScreen::onEncoder(uint8_t encoder, int8_t steps, bool pressed) {
  (void)pressed;  // los pulsadores no hacen nada aqui
  if (steps == 0) return;
  constexpr int kStep = 5;
  if (encoder == 0 && _hooks.manual()) {
    _hooks.setManualPct(clampPct(_hooks.manualPct() + kStep * steps, kManualFloor), false);
    g_saveBright = true;
    _dirty |= kDirtyBrightness;
  } else if (encoder == 0) {
    int g = _hooks.lightGain() + steps;
    g = g < kGainMin ? kGainMin : g > kGainMax ? kGainMax : g;
    _hooks.setLightGain(int8_t(g), false);
    g_saveBright = true;
    _dirty |= kDirtyBrightness;
  } else {
    const uint8_t v = clampPct(audio::volume() + kStep * steps, 0);
    _setVolume(v, false);
    g_saveVol = true;
    audio::play(audio::Sound::Click);
  }
  g_saveAt = millis() + kSaveDelayMs;
}

// ---------------------------------------------------------------------------
// Pintado
// ---------------------------------------------------------------------------

void SettingsScreen::_renderHeader(Canvas& c) {
  const Theme& t = theme::active();
  const Accent a = accent();

  // Izquierda (0..352): boton Volver y titulo centrado en la pantalla.
  {
    TFT_eSprite& r = c.open(0, 0, 352, kHeaderH, t.background);
    r.fillSmoothRoundRect(kBackX, kBackY, kBackW, kBackH, kBackH / 2, t.secondaryBackground, t.background);
    // Flecha hacia la izquierda: dos trazos gruesos.
    const int16_t ax = kBackX + 20, ay = kBackY + kBackH / 2;
    r.drawWideLine(ax + 7, ay - 8, ax, ay, 3, t.foreground, t.secondaryBackground);
    r.drawWideLine(ax, ay, ax + 7, ay + 8, 3, t.foreground, t.secondaryBackground);
    c.setFont(fonts::Body16);
    r.setTextDatum(ML_DATUM);
    r.setTextColor(t.foreground, t.secondaryBackground);
    r.drawString("Volver", ax + 18, ay - fonts::Body16.baselineFix);

    c.setFont(fonts::Header24);
    r.setTextDatum(MC_DATUM);
    r.setTextColor(t.foreground, t.background);
    r.drawString("Ajustes", kHalf, kHeaderH / 2 - fonts::Header24.baselineFix);
    r.drawFastHLine(kMarginX, kHeaderH - 1, 352 - kMarginX, t.calendarLine);
    // Marca de acento bajo el titulo.
    r.fillRect(kHalf - 18, kHeaderH - 3, 36, 3, a.fill);
    c.commit();
  }
  {
    TFT_eSprite& r = c.open(352, 0, kW - 352, kHeaderH, t.background);
    r.drawFastHLine(0, kHeaderH - 1, kW - 352 - kMarginX, t.calendarLine);
    c.commit();
  }
}

void SettingsScreen::_renderBrightness(Canvas& c) {
  const uint8_t b = _hooks.brightness();
  const int8_t g = _hooks.lightGain();
  const bool manual = _hooks.manual();
  _shownBrightness = b;
  _shownGain = g;
  _shownManual = int8_t(manual);

  char value[12];
  snprintf(value, sizeof(value), "%u %%", b);
  if (manual) {
    const float f = float(_hooks.manualPct() - kManualFloor) / float(100 - kManualFloor);
    _renderSliderRow(c, kBrightTop, "Brillo", value, f, -1.0f, 1,
                     "Manual: el sensor de luz no cambia el brillo.");
    return;
  }
  char note[72];
  if (g == 0) {
    snprintf(note, sizeof(note), "Automático. Sensor x1: súbelo si se ve oscuro.");
  } else {
    snprintf(note, sizeof(note), "Automático, con el sensor x%.1f (la marca es x1).",
             LightSensor::gainOf(g));
  }
  _renderSliderRow(c, kBrightTop, "Brillo", value, gainPos(g), gainPos(0), 0, note);
}

void SettingsScreen::_renderVolume(Canvas& c) {
  const uint8_t v = audio::volume();
  char value[12];
  if (v == 0) snprintf(value, sizeof(value), "Silencio");
  else snprintf(value, sizeof(value), "%u %%", v);
  _renderSliderRow(c, kVolTop, "Volumen", value, v / 100.0f, -1.0f, -1,
                   "Altavoz de la placa. Al soltar suena un clic de prueba.");
}

void SettingsScreen::_renderSliderRow(Canvas& c, int16_t top, const char* label, const char* value,
                                      float f, float mark, int8_t mode, const char* note) {
  const Theme& t = theme::active();
  const Accent a = accent();
  const int16_t labelCy = kLabelH / 2;

  // Rotulo a la izquierda. Con selector, el valor va justo detras del rotulo
  // y el selector ocupa la derecha; sin el, el valor va a la derecha.
  {
    TFT_eSprite& r = c.open(0, top, kHalf, kLabelH, t.background);
    c.setFont(fonts::Body20);
    r.setTextDatum(ML_DATUM);
    r.setTextColor(t.foreground, t.background);
    r.drawString(label, kMarginX, labelCy - fonts::Body20.baselineFix);
    if (mode >= 0) {
      r.setTextColor(t.secondaryForeground, t.background);
      r.drawString(value, kMarginX + r.textWidth(label) + 18, labelCy - fonts::Body20.baselineFix);
    }
    c.commit();
  }
  {
    TFT_eSprite& r = c.open(kHalf, top, kHalf, kLabelH, t.background);
    if (mode < 0) {
      c.setFont(fonts::Body20);
      r.setTextDatum(MR_DATUM);
      r.setTextColor(t.foreground, t.background);
      r.drawString(value, kW - kMarginX - kHalf, labelCy - fonts::Body20.baselineFix);
    } else {
      // Selector de dos segmentos: el marcado, relleno; el otro, solo contorno.
      const int16_t x0 = kSegX - kHalf, y = labelCy - kSegH / 2;
      r.fillSmoothRoundRect(x0, y, 2 * kSegW, kSegH, kSegH / 2, t.calendarLine, t.background);
      r.fillSmoothRoundRect(x0 + 1, y + 1, 2 * kSegW - 2, kSegH - 2, kSegH / 2 - 1, t.background,
                            t.calendarLine);
      const int16_t selX = x0 + (mode == 1 ? kSegW : 0);
      r.fillSmoothRoundRect(selX, y, kSegW, kSegH, kSegH / 2, a.fill, t.background);
      c.setFont(fonts::Tiny8);
      r.setTextDatum(MC_DATUM);
      const char* names[2] = {"AUTO", "MANUAL"};
      for (int8_t i = 0; i < 2; ++i) {
        const bool on = i == mode;
        r.setTextColor(on ? a.ink : t.secondaryForeground, on ? a.fill : t.background);
        r.drawString(names[i], x0 + i * kSegW + kSegW / 2, labelCy - fonts::Tiny8.baselineFix);
      }
    }
    c.commit();
  }

  // Deslizador, en dos mitades: cada una dibuja todo en coordenadas de
  // pantalla desplazadas y el sprite recorta lo que no le toca.
  const int16_t thumbX = kTrackX0 + int16_t(f * kTrackW + 0.5f);
  const int16_t markX = kTrackX0 + int16_t(mark * kTrackW + 0.5f);
  const int16_t cy = kSliderH / 2;
  for (int16_t rx = 0; rx < kW; rx += kHalf) {
    TFT_eSprite& r = c.open(rx, top + kLabelH, kHalf, kSliderH, t.background);
    if (mark >= 0) {
      // Marca del valor de fabrica: un trazo por encima y por debajo de la pista.
      r.fillRect(markX - 1 - rx, cy - kThumbR - 4, 3, 2 * kThumbR + 8, t.secondaryForeground);
    }
    r.fillSmoothRoundRect(kTrackX0 - rx, cy - kTrackH / 2, kTrackW, kTrackH, kTrackH / 2,
                          t.calendarLine, t.background);
    if (thumbX > kTrackX0) {
      r.fillSmoothRoundRect(kTrackX0 - rx, cy - kTrackH / 2, thumbX - kTrackX0, kTrackH, kTrackH / 2,
                            a.fill, t.background);
    }
    r.fillSmoothCircle(thumbX - rx, cy, kThumbR, a.fill, t.background);
    r.fillSmoothCircle(thumbX - rx, cy, kThumbR - 6, t.background, a.fill);
    c.commit();
  }

  // Nota bajo el deslizador (una sola region de 352: el texto es corto).
  {
    TFT_eSprite& r = c.open(kMarginX, top + kLabelH + kSliderH, 352, kNoteH, t.background);
    c.setFont(fonts::Tiny8);
    r.setTextDatum(ML_DATUM);
    r.setTextColor(t.secondaryForeground, t.background);
    r.drawString(note, kTrackX0 - kMarginX, kNoteH / 2 - fonts::Tiny8.baselineFix);
    c.commit();
  }
}

void SettingsScreen::_renderFooter(Canvas& c) {
  const Theme& t = theme::active();
  constexpr int16_t kH = layout::kScreenH - kFooterY;
  TFT_eSprite& r = c.open((kW - 352) / 2, kFooterY, 352, kH, t.background);
  c.setFont(fonts::Tiny8);
  r.setTextDatum(MC_DATUM);
  r.setTextColor(t.secondaryForeground, t.background);
  r.drawString("Botón: volver     Encoder 1: brillo     Encoder 2: volumen", 176,
               kH / 2 - fonts::Tiny8.baselineFix);
  c.commit();
}
