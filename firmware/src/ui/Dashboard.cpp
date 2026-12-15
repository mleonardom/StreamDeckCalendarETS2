#include "ui/Dashboard.h"

#include "Defaults.h"
#include "Layout.h"
#include "core/Display.h"
#include "core/DashSettings.h"
#include "core/Cluster.h"
#include "ui/Pages.h"

namespace {

// Suavizado exponencial en enteros. Sin esto el arco y la barra de RPM tiemblan
// con el ruido de muestreo a 10 Hz; con esto siguen al dato sin vibrar.
uint16_t smooth(uint16_t shown, uint16_t target, uint8_t pct) {
  const int32_t delta = int32_t(target) - int32_t(shown);
  if (delta == 0) return shown;
  int32_t step = delta * pct / 100;
  if (step == 0) step = delta > 0 ? 1 : -1;  // sin esto nunca llegaria al final
  return uint16_t(int32_t(shown) + step);
}

int16_t arcSegmentFor(uint16_t speed) {
  namespace lp = layout::p1;
  const uint32_t scaled = uint32_t(speed) * lp::kArcSegments / lp::kSpeedFullScale;
  return int16_t(min<uint32_t>(scaled, lp::kArcSegments));
}

}  // namespace

void Dashboard::begin(Canvas& c, uint8_t page) {
  _page = page < pages::kCount ? page : 0;
  _prev = Ets2State{};
  redrawAll();
  (void)c;
}

void Dashboard::redrawAll() {
  _pageChanged = true;
  _dirty = zone::kAll;
}

void Dashboard::setPage(uint8_t page) {
  if (page >= pages::kCount || page == _page) return;
  _page = page;
  dashcfg::setPage(page);
  redrawAll();
  Serial.printf("[ui] pagina %u (%s)\n", _page, pages::name(_page));
}

void Dashboard::nextPage() { setPage(uint8_t((_page + 1) % pages::kCount)); }

void Dashboard::prevPage() {
  setPage(uint8_t((_page + pages::kCount - 1) % pages::kCount));
}

void Dashboard::onTouchDown(int16_t x, int16_t y) {
  // Solo el cuerpo cambia de pagina: las franjas de navegacion y de testigos se
  // dejan libres para no cambiar de vista por un roce al mirar los testigos.
  if (y < layout::kBodyY || y >= layout::kBodyY + layout::kBodyH) return;
  if (x < layout::kScreenW / 3) {
    prevPage();
  } else if (x > 2 * layout::kScreenW / 3) {
    nextPage();
  }
}

void Dashboard::onNewState(const Ets2State& state) {
  _dirty |= pages::diff(_page, _prev, state);
  _prev = state;
}

void Dashboard::tick(Canvas& c, const Ets2State& state, LinkState link, uint32_t now) {
  // ---- Politicas de degradacion -------------------------------------------
  const uint32_t age = state.stamp == 0 ? UINT32_MAX : now - state.stamp;
  const bool stale = age > defaults::kStaleMs;
  const bool dead = age > defaults::kDeadMs;

  if (stale != _stale) {
    _stale = stale;
    _dirty |= zone::kAllTell;  // al quedarse sin datos se apagan todos
    Serial.printf("[ui] datos %s (%lu ms)\n", stale ? "rancios" : "frescos", age);
  }
  if (dead != _dead) {
    _dead = dead;
    _dirty = zone::kAll;  // los numeros pasan a "--" o vuelven
    Serial.printf("[ui] datos %s (%lu ms)\n", dead ? "muertos" : "vivos", age);
  }

  // ---- Fases de parpadeo ---------------------------------------------------
  //
  // Al activarse un intermitente se reinicia la fase en ENCENDIDO. Sin esto, el
  // testigo entraba en cualquier punto del ciclo libre: al accionar la palanca
  // podia tardar hasta 360 ms en encender, o encender e irse al instante. Se
  // percibe como un parpadeo irregular aunque el periodo sea exacto.
  const bool blinkersNow = state.blinkLeft || state.blinkRight || state.beacon;
  if (blinkersNow && !_blinkersWere) {
    _blinkAt = now;
    _blinkOn = true;
    _dirty |= zone::kTell(0) | zone::kTell(3) | zone::kTell(9);
  }
  _blinkersWere = blinkersNow;

  if (now - _blinkAt >= defaults::kBlinkerHalfMs) {
    _blinkAt = now;
    _blinkOn = !_blinkOn;
    if (state.blinkLeft) _dirty |= zone::kTell(0);
    if (state.beacon) _dirty |= zone::kTell(3);
    if (state.blinkRight) _dirty |= zone::kTell(9);
  }

  if (now - _alertAt >= defaults::kBlinkMs) {
    _alertAt = now;
    _alertOn = !_alertOn;
    if (state.airEmerg) _dirty |= zone::kTell(4);
    if (state.fuelWarn) _dirty |= zone::kTell(7);
    if (_overLevel >= 1) _dirty |= zone::kLimit;
    if (_overLevel >= 2) _dirty |= zone::kSpeed;
    if (_overLevel >= 3) _dirty |= zone::kFrame;
  }

  // ---- Exceso de velocidad, con histeresis --------------------------------
  // Sin tolerancia ni retencion la alerta se enciende y apaga sola justo en el
  // limite, que es exactamente donde uno conduce.
  uint8_t level = 0;
  if (!dead && state.limit > 0) {
    const int32_t over = int32_t(state.speed) - int32_t(state.limit);
    if (over > defaults::kOverLimitFrame) {
      level = 3;
    } else if (over > defaults::kOverLimitDigits) {
      level = 2;
    } else if (over > defaults::kOverLimitTol) {
      level = 1;
    }
  }

  if (level > _overLevel) {
    // Subir es inmediato: avisar tarde no sirve de nada.
    _overLevel = level;
    _overSince = now;
    _underSince = 0;
    _dirty |= zone::kLimit | zone::kSpeed | zone::kFrame;
  } else if (level < _overLevel) {
    if (_underSince == 0) _underSince = now;
    if (now - _underSince >= defaults::kOverLimitHoldMs) {
      _overLevel = level;
      _underSince = 0;
      _dirty |= zone::kLimit | zone::kSpeed | zone::kFrame;
    }
  } else {
    _underSince = 0;
  }

  // ---- Suavizado -----------------------------------------------------------
  const uint16_t speedTarget = dead ? 0 : state.speed;
  const uint16_t rpmTarget = dead ? 0 : state.rpm;
  const uint16_t newSpeed = smooth(_speedShown, speedTarget, defaults::kSmoothingPct);
  const uint16_t newRpm = smooth(_rpmShown, rpmTarget, defaults::kSmoothingPct);

  if (newRpm != _rpmShown) {
    _rpmShown = newRpm;
    _dirty |= zone::kRpm;
  }
  if (newSpeed != _speedShown) {
    _speedShown = newSpeed;
    const int16_t seg = arcSegmentFor(_speedShown);
    if (seg != _arcFilled) {
      _arcFilled = seg;
      _dirty |= zone::kArc;  // el arco entero, por bandas
    }
  }

  if (_dirty == 0 && !_pageChanged) return;

  // ---- Vista ---------------------------------------------------------------
  _view.s = &state;
  _view.link = link;
  _view.stale = _stale;
  _view.dead = _dead;
  _view.blinkOn = _blinkOn;
  _view.alertOn = _alertOn;
  _view.overLevel = _overLevel;
  _view.speedShown = _speedShown;
  _view.rpmShown = _rpmShown;

  const uint16_t rpmMax = state.rpmMax > 0 ? state.rpmMax : defaults::kDefaultRpmMax;
  _view.rpmPct = uint8_t(min<uint32_t>(uint32_t(_rpmShown) * 100 / rpmMax, 100));

  if (_pageChanged) {
    display::tft.fillScreen(cluster::kBg);
    _pageChanged = false;
    _dirty = zone::kAll;
  }

  pages::render(_page, c, _view, _dirty);
  _dirty = 0;
}
