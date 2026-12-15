#include "ui/DeckScreen.h"

#include "core/Display.h"
#include "core/Fonts.h"
#include "core/Theme.h"
#include "hw/Audio.h"
#include "usb/UsbHid.h"

namespace ld = layout::deck;

void DeckScreen::begin(Canvas& c) {
  (void)c;
  _page = 0;
  _pressed = kNone;
  _dirtyKeys = 0;
  _dirtyBar = false;
}

void DeckScreen::redrawAll(Canvas& c) {
  display::tft.fillScreen(theme::active().background);
  for (uint8_t i = 0; i < ld::kCount; ++i) _renderKey(c, i);
  _renderBar(c);
  _dirtyKeys = 0;
  _dirtyBar = false;
}

void DeckScreen::tick(Canvas& c) {
  // La franja dice si el PC ve el teclado: sin eso, una tecla que "no hace
  // nada" no se distingue de un cable solo de carga.
  if (usbhid::ready() != _usbShown) _dirtyBar = true;

  if (_dirtyKeys != 0) {
    for (uint8_t i = 0; i < ld::kCount; ++i) {
      if (_dirtyKeys & (1u << i)) _renderKey(c, i);
    }
    _dirtyKeys = 0;
  }
  if (_dirtyBar) {
    _renderBar(c);
    _dirtyBar = false;
  }
}

int8_t DeckScreen::_hit(int16_t x, int16_t y) const {
  for (uint8_t i = 0; i < ld::kCount; ++i) {
    const int16_t kx = ld::keyX(i), ky = ld::keyY(i);
    if (x >= kx && x < kx + ld::kKey && y >= ky && y < ky + ld::kKey) return int8_t(i);
  }
  return kNone;  // los huecos entre teclas no cuentan
}

void DeckScreen::onTouchDown(int16_t x, int16_t y) {
  const int8_t k = _hit(x, y);
  if (k == kNone) return;
  if (deck::page(_page).keys[k].action.type == deck::ActionType::None) return;
  _pressed = k;
  _pressedAt = millis();
  _dirtyKeys |= (1u << k);  // el realce se ve al instante, antes de soltar
}

void DeckScreen::onTouchUp() {
  if (_pressed == kNone) return;
  const uint8_t k = uint8_t(_pressed);
  const bool longPress = millis() - _pressedAt >= kLongPressMs;
  _pressed = kNone;
  _dirtyKeys |= (1u << k);
  audio::play(audio::Sound::Click);

  const deck::Key& key = deck::page(_page).keys[k];
  Serial.printf("[deck] pagina %u tecla %u '%s'%s\n", _page + 1, k + 1, key.label,
                longPress ? " (larga)" : "");

  if (key.action.type == deck::ActionType::Page) {
    _goTo(uint8_t(key.action.code));
    return;
  }
  if (_onKey != nullptr) _onKey(key.action, longPress);
}

void DeckScreen::goHome() { _goTo(0); }

void DeckScreen::nextPage() { _goTo(uint8_t((_page + 1) % deck::pageCount())); }

void DeckScreen::prevPage() {
  _goTo(uint8_t((_page + deck::pageCount() - 1) % deck::pageCount()));
}

void DeckScreen::_goTo(uint8_t page) {
  if (page >= deck::pageCount() || page == _page) return;
  _page = page;
  _pressed = kNone;
  _dirtyKeys = kAllKeys;
  _dirtyBar = true;
}

void DeckScreen::_renderKey(Canvas& c, uint8_t i) {
  const Theme& t = theme::active();
  const deck::Key& key = deck::page(_page).keys[i];

  TFT_eSprite& r = c.open(ld::keyX(i), ld::keyY(i), ld::kKey, ld::kKey, t.background);

  if (key.action.type == deck::ActionType::None) {
    // Hueco: solo un contorno tenue, para que la rejilla no parezca rota.
    r.drawRoundRect(0, 0, ld::kKey, ld::kKey, ld::kRadius, t.calendarLine);
    c.commit();
    return;
  }

  // Al pulsar se invierte: fondo blanco y rotulo del color de la tecla.
  const bool pressed = (_pressed == int8_t(i));
  const uint16_t fill = pressed ? TFT_WHITE : key.color;
  const uint16_t ink = pressed ? key.color : TFT_WHITE;
  r.fillSmoothRoundRect(0, 0, ld::kKey, ld::kKey, ld::kRadius, fill, t.background);

  const bool hasHint = key.hint != nullptr && key.hint[0] != '\0';
  const int16_t cx = ld::kKey / 2;
  const int16_t maxW = ld::kKey - 8;

  // Rotulo: fuente normal y, si no cabe, la pequena. MC_DATUM centra la caja
  // de la fuente, que incluye el hueco de los descendentes: sin restar
  // baselineFix el texto queda bajo, como en el resto de la UI.
  const FontDef* labelFont = &fonts::Body16;
  c.setFont(*labelFont);
  if (r.textWidth(key.label) > maxW) {
    labelFont = &fonts::Tiny8;
    c.setFont(*labelFont);
  }
  r.setTextDatum(MC_DATUM);
  r.setTextColor(ink, fill);
  const int16_t labelY = hasHint ? ld::kKey / 2 - 8 : ld::kKey / 2;
  r.drawString(key.label, cx, labelY - labelFont->baselineFix);

  if (hasHint) {
    c.setFont(fonts::Tiny8);
    r.setTextColor(ink, fill);
    r.drawString(key.hint, cx, ld::kKey / 2 + 16 - fonts::Tiny8.baselineFix);
  }
  c.commit();
}

void DeckScreen::_renderBar(Canvas& c) {
  const Theme& t = theme::active();
  c.setFont(fonts::Body16);

  TFT_eSprite& l = c.open(0, ld::kBarY, ld::kBarHalfW, ld::kBarH, t.background);
  l.setTextDatum(ML_DATUM);
  l.setTextColor(t.foreground, t.background);
  l.drawString(deck::page(_page).name, ld::kX0 + 4, ld::kBarH / 2 - fonts::Body16.baselineFix);
  c.commit();

  _usbShown = usbhid::ready();
  TFT_eSprite& rr = c.open(ld::kBarHalfW, ld::kBarY, ld::kBarHalfW, ld::kBarH, t.background);
  rr.setTextDatum(MR_DATUM);
  char buf[32];
  snprintf(buf, sizeof(buf), "%s   %u/%u", _usbShown ? "USB" : "sin USB", _page + 1,
           deck::pageCount());
  rr.setTextColor(_usbShown ? t.secondaryForeground : t.warning, t.background);
  rr.drawString(buf, ld::kBarHalfW - ld::kX0 - 4, ld::kBarH / 2 - fonts::Body16.baselineFix);
  c.commit();
}
