#include "ui/StatusOverlay.h"

#include "Layout.h"
#include "core/Theme.h"

namespace {
constexpr int16_t kX = 200;
constexpr int16_t kY = 302;
constexpr int16_t kW = layout::kScreenW - kX - 4;
constexpr int16_t kH = 17;
}  // namespace

StatusOverlay::StatusOverlay() { setBounds(kX, kY, kW, kH); }

void StatusOverlay::set(const char* text, StatusLevel level, uint32_t autoHideMs) {
  char next[sizeof(_text)] = {};
  if (text != nullptr) strlcpy(next, text, sizeof(next));

  if (strcmp(next, _text) == 0 && level == _level) {
    // Mismo mensaje: solo se refresca la caducidad.
    _hideAt = autoHideMs ? millis() + autoHideMs : 0;
    return;
  }

  strlcpy(_text, next, sizeof(_text));
  _level = level;
  _hideAt = autoHideMs ? millis() + autoHideMs : 0;
  markDirty();
}

void StatusOverlay::clear() { set(nullptr); }

void StatusOverlay::tick() {
  if (_hideAt != 0 && millis() >= _hideAt) clear();
}

void StatusOverlay::render(Canvas& c) {
  const Theme& t = theme::active();

  uint16_t color = t.secondaryForeground;
  switch (_level) {
    case StatusLevel::Warning: color = t.warning; break;
    case StatusLevel::Error: color = t.error; break;
    case StatusLevel::Ok: color = t.info; break;
    case StatusLevel::Info: break;
  }

  TFT_eSprite& r = c.open(kX, kY, kW, kH, t.background);
  if (_text[0] != '\0') {
    c.setFont(fonts::Tiny8);
    r.setTextDatum(TR_DATUM);
    r.setTextColor(color, t.background);
    r.drawString(_text, kW - 2, 2 - fonts::Tiny8.baselineFix);
  }
  c.commit();
}
