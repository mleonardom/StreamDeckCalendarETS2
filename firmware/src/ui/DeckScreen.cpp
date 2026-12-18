#include "ui/DeckScreen.h"

#include "core/Display.h"
#include "core/Fonts.h"
#include "core/Settings.h"
#include "core/Theme.h"
#include "model/TimeService.h"
#include "deck/Actions.h"
#include "deck/IconCache.h"
#include "hw/Audio.h"
#include "usb/HostLink.h"
#include "usb/UsbHid.h"

namespace ld = layout::deck;

bool DeckScreen::isEmpty(const deck::Key& k) {
  return k.label[0] == '\0' && k.icon[0] == '\0' && k.action.type == deck::ActionType::None;
}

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
  // La franja dice si el PC ve el teclado y si la app esta conectada: sin
  // eso, una tecla que "no hace nada" no se distingue de un cable solo de
  // carga o de la app cerrada.
  if (usbhid::ready() != _usbShown || hostlink::appConnected() != _appShown) _dirtyBar = true;

  if (_dirtyKeys != 0) {
    for (uint8_t i = 0; i < ld::kCount; ++i) {
      if (_dirtyKeys & (1u << i)) _renderKey(c, i);
    }
    _dirtyKeys = 0;
  }
  if (_dirtyBar) {
    _renderBar(c);  // incluye el reloj
    _dirtyBar = false;
  } else if (_clockKey() != _clockShown) {
    _renderClock(c);
  }
}

// Lo que cambia lo que se ve del reloj: hora, minuto y formato. -1 sin hora.
int16_t DeckScreen::_clockKey() {
  // peek() y no hours()/minutes(): esos solo avanzan con el calendario a la vista.
  struct tm now;
  if (!timeservice::peek(&now)) return -1;
  const int16_t hm = now.tm_hour * 60 + now.tm_min;
  return settings::config().ampm ? int16_t(hm + 2000) : hm;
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

  const deck::Key& key = deck::page(_page).keys[k];
  const deck::Action& a = key.action;
  Serial.printf("[deck] pagina %u tecla %u '%s'%s\n", _page + 1, k + 1, key.label,
                longPress ? " (larga)" : "");

  // La app recibe todas las pulsaciones (le sirven para reflejarlas), pero
  // solo actua en las suyas.
  hostlink::sendKeyEvent(_page, k, a.type, longPress);

  if (deck::needsApp(a) && !hostlink::appConnected()) {
    Serial.println("[deck] accion de la app, pero la app no esta conectada");
    audio::play(audio::Sound::Error);
    return;
  }
  audio::play(audio::Sound::Click);
  if (a.type == deck::ActionType::Page) {
    _runPage(a.code);
  } else {
    deck::runLocal(a);
  }
}

void DeckScreen::onEncoder(uint8_t encoder, int8_t steps, bool pressed) {
  if (encoder >= deck::kEncoders) return;
  uint8_t input;
  if (steps < 0) input = uint8_t(deck::EncInput::Left);
  else if (steps > 0) input = uint8_t(deck::EncInput::Right);
  else if (pressed) input = uint8_t(deck::EncInput::Press);
  else return;  // soltar el pulsador no hace nada

  const deck::Action& a = deck::page(_page).encoders[encoder][input];
  hostlink::sendEncoderEvent(_page, encoder, input, a.type);
  if (deck::needsApp(a)) {
    if (!hostlink::appConnected()) audio::play(audio::Sound::Error);
    return;
  }
  if (a.type == deck::ActionType::Page) {
    _runPage(a.code);
  } else {
    deck::runLocal(a);
  }
}

void DeckScreen::_runPage(uint16_t code) {
  switch (code) {
    case deck::kPageNext: nextPage(); break;
    case deck::kPagePrev: prevPage(); break;
    case deck::kPageHome: goHome(); break;
    default: _goTo(uint8_t(code)); break;
  }
}

void DeckScreen::goHome() { _goTo(0); }

void DeckScreen::nextPage() {
  if (deck::pageCount() > 0) _goTo(uint8_t((_page + 1) % deck::pageCount()));
}

void DeckScreen::prevPage() {
  if (deck::pageCount() > 0) _goTo(uint8_t((_page + deck::pageCount() - 1) % deck::pageCount()));
}

void DeckScreen::onConfigReloaded() {
  if (_page >= deck::pageCount()) _page = 0;
  _pressed = kNone;
  _dirtyKeys = kAllKeys;
  _dirtyBar = true;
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

  if (isEmpty(key)) {
    // Hueco: solo un contorno tenue, para que la rejilla no parezca rota.
    r.drawRoundRect(0, 0, ld::kKey, ld::kKey, ld::kRadius, t.calendarLine);
    c.commit();
    return;
  }

  const bool pressed = (_pressed == int8_t(i));
  const int16_t cx = ld::kKey / 2;
  const uint16_t* icon = icons::get(key.icon);

  if (icon != nullptr) {
    // Icono: ocupa la tecla menos un marco de 3 px, que es el color de la
    // tecla (o blanco al pulsar). El rotulo, si lo hay, va encima abajo.
    r.fillSmoothRoundRect(0, 0, ld::kKey, ld::kKey, ld::kRadius, pressed ? TFT_WHITE : key.color,
                          t.background);
    const int16_t m = (ld::kKey - icons::kSize) / 2;
    r.pushImage(m, m, icons::kSize, icons::kSize, icon);
    if (key.label[0] != '\0') {
      c.setFont(fonts::Tiny8);
      r.setTextDatum(BC_DATUM);
      // Sin color de fondo, la fuente suave se mezcla con el icono; la sombra
      // negra desplazada un pixel lo hace legible sobre cualquier dibujo.
      const int16_t y = ld::kKey - 6 - fonts::Tiny8.baselineFix;
      r.setTextColor(TFT_BLACK);
      r.drawString(key.label, cx + 1, y + 1);
      r.setTextColor(TFT_WHITE);
      r.drawString(key.label, cx, y);
    }
    c.commit();
    return;
  }

  // Sin icono: tecla de color con rotulo. Al pulsar se invierte.
  const uint16_t fill = pressed ? TFT_WHITE : key.color;
  const uint16_t ink = pressed ? key.color : TFT_WHITE;
  r.fillSmoothRoundRect(0, 0, ld::kKey, ld::kKey, ld::kRadius, fill, t.background);

  const bool hasHint = key.hint[0] != '\0';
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

namespace {

// Acento de la franja. El `info` del tema claro es cian puro, que sobre blanco
// no se ve (comprobado en la placa): ahi se usa el azul de las teclas de
// sistema. Y el texto sobre el acento, el que contraste en cada tema.
struct Accent {
  uint16_t fill;
  uint16_t ink;
};
Accent accent() {
  if (theme::activeId() == ThemeId::Light) return {0x2B76 /* #2F6FB0 */, TFT_WHITE};
  return {theme::active().info, TFT_BLACK};
}

// Etiqueta de estado redondeada: rellena si `on`, solo contorno si no.
void drawChip(TFT_eSprite& r, int16_t x, int16_t cy, const char* text, bool on, uint16_t offColor,
              uint16_t bg) {
  const Accent a = accent();
  const uint16_t onColor = a.fill;
  constexpr int16_t kW = 44, kH = 20;
  const int16_t y = cy - kH / 2;
  if (on) {
    r.fillSmoothRoundRect(x, y, kW, kH, kH / 2, onColor, bg);
  } else {
    r.fillSmoothRoundRect(x, y, kW, kH, kH / 2, offColor, bg);
    r.fillSmoothRoundRect(x + 1, y + 1, kW - 2, kH - 2, kH / 2 - 1, bg, offColor);
  }
  r.setTextDatum(MC_DATUM);
  r.setTextColor(on ? a.ink : offColor, on ? onColor : bg);
  r.drawString(text, x + kW / 2, cy - fonts::Tiny8.baselineFix);
}

}  // namespace

namespace {
constexpr int16_t kZoneW = layout::kScreenW / 3;  // 160
constexpr int16_t kBarCy = ld::kBarH / 2 + 1;
}  // namespace

// Centro de la franja: la hora, para verla de un vistazo como en el calendario
// (el usuario la buscaba ahi por costumbre). Sin segundos: cambiaria cada
// segundo un sprite entero para un dato que aqui no hace falta.
void DeckScreen::_renderClock(Canvas& c) {
  const Theme& t = theme::active();
  _clockShown = _clockKey();

  char hm[8];
  const char* suffix = nullptr;
  if (_clockShown < 0) {
    strcpy(hm, "--:--");
  } else {
    const int hm24 = _clockShown % 2000;  // sin la marca de 12 h
    int h = hm24 / 60;
    if (settings::config().ampm) {
      suffix = h >= 12 ? "PM" : "AM";
      if (h == 0) h = 12;
      else if (h > 12) h -= 12;
    }
    snprintf(hm, sizeof(hm), "%d:%02d", h, hm24 % 60);
  }

  TFT_eSprite& r = c.open(kZoneW, ld::kBarY, kZoneW, ld::kBarH, t.background);
  r.drawFastHLine(0, 0, kZoneW, t.calendarLine);

  // Hora en 24 px y, en formato 12 h, AM/PM pequeno detras: el conjunto
  // centrado. ML_DATUM con la correccion de linea base, como el resto.
  c.setFont(fonts::Header24);
  const int16_t hmW = r.textWidth(hm);
  int16_t sufW = 0;
  if (suffix != nullptr) {
    c.setFont(fonts::Tiny8);
    sufW = r.textWidth(suffix) + 4;
    c.setFont(fonts::Header24);
  }
  const int16_t x = (kZoneW - hmW - sufW) / 2;
  r.setTextDatum(ML_DATUM);
  r.setTextColor(t.clockForeground, t.background);
  r.drawString(hm, x, kBarCy - fonts::Header24.baselineFix);
  if (suffix != nullptr) {
    c.setFont(fonts::Tiny8);
    r.setTextColor(t.secondaryForeground, t.background);
    r.drawString(suffix, x + hmW + 4, kBarCy + 2 - fonts::Tiny8.baselineFix);
  }
  c.commit();
}

// La franja va en tres trozos (el sprite no llega a 480 de ancho):
//   [ marca + nombre de pagina + puntos ] [ hora ] [ USB  APP ]
// con una linea fina encima que la separa de la rejilla.
void DeckScreen::_renderBar(Canvas& c) {
  const Theme& t = theme::active();
  const int16_t cy = kBarCy;

  // Izquierda: nombre de la pagina con una marca de color delante y, detras,
  // un punto por pagina. Si no caben los puntos, "3/20"; si tampoco, nada (el
  // nombre manda).
  {
    TFT_eSprite& r = c.open(0, ld::kBarY, kZoneW, ld::kBarH, t.background);
    r.drawFastHLine(ld::kX0, 0, kZoneW - ld::kX0, t.calendarLine);
    r.fillSmoothRoundRect(ld::kX0 + 2, cy - 8, 4, 16, 2, accent().fill, t.background);
    c.setFont(fonts::Body16);
    r.setTextDatum(ML_DATUM);
    r.setTextColor(t.foreground, t.background);
    const int16_t nameX = ld::kX0 + 14;
    r.drawString(deck::page(_page).name, nameX, cy - fonts::Body16.baselineFix);

    const uint8_t n = deck::pageCount();
    const int16_t from = nameX + r.textWidth(deck::page(_page).name) + 10;
    const int16_t room = kZoneW - 6 - from;
    constexpr int16_t kStep = 11, kR = 3;
    if (n > 1 && (n - 1) * kStep + 2 * (kR + 1) <= room) {
      const int16_t x0 = from + kR + 1;
      for (uint8_t i = 0; i < n; ++i) {
        const int16_t x = x0 + i * kStep;
        if (i == _page) {
          r.fillSmoothCircle(x, cy, kR + 1, accent().fill, t.background);
        } else {
          r.fillSmoothCircle(x, cy, kR, t.calendarLine, t.background);
        }
      }
    } else if (n > 1) {
      char buf[12];
      snprintf(buf, sizeof(buf), "%u/%u", _page + 1, n);
      c.setFont(fonts::Tiny8);
      if (r.textWidth(buf) <= room) {
        r.setTextDatum(ML_DATUM);
        r.setTextColor(t.secondaryForeground, t.background);
        r.drawString(buf, from, cy - fonts::Tiny8.baselineFix);
      }
    }
    c.commit();
  }

  _renderClock(c);

  // Derecha: estado del USB (el teclado) y de la app.
  _usbShown = usbhid::ready();
  _appShown = hostlink::appConnected();
  {
    TFT_eSprite& r = c.open(2 * kZoneW, ld::kBarY, kZoneW, ld::kBarH, t.background);
    r.drawFastHLine(0, 0, kZoneW - ld::kX0, t.calendarLine);
    c.setFont(fonts::Tiny8);
    const int16_t right = kZoneW - ld::kX0;
    // Sin USB es un problema (las teclas no llegan): contorno naranja. Sin app
    // es lo normal si no se usa: contorno gris.
    drawChip(r, right - 44, cy, "APP", _appShown, t.calendarLine, t.background);
    drawChip(r, right - 44 - 6 - 44, cy, "USB", _usbShown, t.warning, t.background);
    c.commit();
  }
}
