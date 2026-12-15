#include "ui/SceneButton.h"

#include "Layout.h"
#include "core/Theme.h"
#include "model/SceneStore.h"
#include "model/SceneTimers.h"

namespace ls = layout::scenes;

namespace {

// Oscurece un RGB565 mezclandolo hacia negro. Se usa para el estado pulsado,
// para atenuar mientras se publica y para el tramo ya consumido de la barra.
uint16_t darken(uint16_t color, uint8_t percent) {
  uint16_t r = (color >> 11) & 0x1F;
  uint16_t g = (color >> 5) & 0x3F;
  uint16_t b = color & 0x1F;
  r = uint16_t(r * (100 - percent) / 100);
  g = uint16_t(g * (100 - percent) / 100);
  b = uint16_t(b * (100 - percent) / 100);
  return uint16_t((r << 11) | (g << 5) | b);
}

// Cuanto de la barra queda vivo, en pixeles.
int16_t barWidth(uint16_t perMille) {
  const int16_t innerW = ls::kButtonW - ls::kBorder * 2;
  return int16_t((int32_t(innerW) * perMille + 500) / 1000);
}

// Duracion en M:SS. La comparten el aviso en reposo y la cuenta atras, para que
// el numero se lea igual antes de pulsar y mientras corre.
void formatMS(uint16_t secs, char* out, size_t len) {
  snprintf(out, len, "%u:%02u", secs / 60, secs % 60);
}

// Reloj diminuto, dibujado con primitivas: los .vlw heredados son subconjuntos
// de ASCII pelado y no traen ningun glifo que sirva, igual que le pasa a los
// signos + y - del temporizador de la cocina.
//
// Las agujas van a las 12 y a las 3, no a una hora bonita: a 11 px de diametro
// cualquier otra combinacion se convierte en un borron.
void drawTinyClock(TFT_eSprite& r, int16_t cx, int16_t cy, uint16_t color, uint16_t bg) {
  r.drawSmoothCircle(cx, cy, ls::kClockR, color, bg);
  r.drawFastVLine(cx, cy - 3, 4, color);
  r.drawFastHLine(cx, cy, 3, color);
}

}  // namespace

void SceneButton::init(uint8_t index) {
  _index = index;
  setId(static_cast<WidgetId>(static_cast<uint8_t>(WidgetId::Scene1) + index));

  const int16_t col = index % 2;
  const int16_t row = index / 2;
  setBounds(ls::kX + col * (ls::kButtonW + ls::kHMargin),
            ls::kY + row * (ls::kButtonH + ls::kVMargin), ls::kButtonW, ls::kButtonH);
}

bool SceneButton::hasScene() const { return scenes::scene(_index).valid; }

const char* SceneButton::value() const { return scenes::scene(_index).value; }

void SceneButton::tickCountdown(uint32_t now) {
  if (_press != PressState::Counting) {
    _barW = -1;  // deja el boton listo para la proxima cuenta atras
    return;
  }

  const uint16_t secs = scenetimers::remaining(_index, now);
  const int16_t bar = barWidth(scenetimers::remainingPerMille(_index, now));
  if (secs == _shownSecs && bar == _barW) return;

  _shownSecs = secs;
  _barW = bar;
  markDirty();
}

void SceneButton::render(Canvas& c) {
  const Theme& t = theme::active();

  TFT_eSprite& r = c.open(_bounds.x, _bounds.y, _bounds.w, _bounds.h, t.background);

  if (!hasScene()) {
    c.commit();  // sin datos aun: hueco limpio, no un boton vacio enganoso
    return;
  }

  uint16_t border = t.sceneBorder[_index];
  uint16_t fill = t.sceneBackground[_index];
  uint16_t label = t.buttonsForeground;
  int16_t offset = 0;

  switch (_press) {
    case PressState::Pressed:
      // Hundido: relleno oscurecido, contenido desplazado 1 px.
      fill = darken(fill, 35);
      offset = 1;
      break;
    case PressState::Sending:
      fill = darken(fill, 20);
      label = t.secondaryForeground;
      break;
    case PressState::Ack:
      border = t.foreground;  // destello del borde
      break;
    case PressState::Error:
      border = t.error;
      fill = darken(fill, 20);
      break;
    case PressState::Counting:
    case PressState::Idle:
      break;
  }

  r.fillSmoothRoundRect(0, 0, _bounds.w, _bounds.h, ls::kRadius, border, t.background);

  if (_press == PressState::Counting) {
    _renderCountdown(c, r, border);
    c.commit();
    return;
  }

  r.fillSmoothRoundRect(ls::kBorder, ls::kBorder, _bounds.w - ls::kBorder * 2,
                        _bounds.h - ls::kBorder * 2, ls::kInnerRadius, fill, border);

  const uint16_t secs = scenes::scene(_index).timerSec;

  c.setFont(fonts::Body16);
  r.setTextColor(label, fill);

  if (secs == 0) {
    // Escena inmediata: rotulo centrado, como ha sido siempre.
    r.setTextDatum(CC_DATUM);
    r.drawString(scenes::scene(_index).label, _bounds.w / 2 + offset,
                 _bounds.h / 2 - fonts::Body16.baselineFix + offset);
  } else {
    // Con temporizador el rotulo sube para dejarle sitio al aviso de abajo.
    r.setTextDatum(C_BASELINE);
    r.drawString(scenes::scene(_index).label, _bounds.w / 2 + offset,
                 ls::kHintLabelBaseline + offset);
    _renderTimerHint(c, r, secs, label, fill, offset);
  }

  // Barra fina de progreso mientras se publica.
  if (_press == PressState::Sending) {
    r.fillRect(ls::kBorder + 2, _bounds.h - ls::kBorder - 4,
               _bounds.w - (ls::kBorder + 2) * 2, 2, t.info);
  }

  c.commit();
}

// Reloj y duracion centrados como un solo grupo bajo el rotulo. Es el unico
// aviso de que pulsar aqui no hace nada de inmediato.
void SceneButton::_renderTimerHint(Canvas& c, TFT_eSprite& r, uint16_t secs, uint16_t color,
                                   uint16_t fill, int16_t offset) {
  char buf[8];
  formatMS(secs, buf, sizeof(buf));

  c.setFont(fonts::Tiny8);  // antes de textWidth: el ancho depende de la fuente activa
  const int16_t clockW = ls::kClockR * 2 + 1;
  const int16_t groupW = clockW + ls::kClockGap + int16_t(r.textWidth(buf));
  const int16_t x0 = (_bounds.w - groupW) / 2 + offset;
  const int16_t baseline = ls::kHintBaseline + offset;

  // El reloj se centra sobre la banda de los digitos (base-8 .. base), no sobre
  // la linea base, o queda colgando por debajo del numero.
  drawTinyClock(r, x0 + ls::kClockR, baseline - 4, color, fill);

  r.setTextDatum(L_BASELINE);
  r.setTextColor(color, fill);
  r.drawString(buf, x0 + clockW + ls::kClockGap, baseline);
}

// El interior deja de ser un relleno plano y pasa a ser la barra: lo que queda
// de tiempo va con el color propio de la escena y lo consumido con su version
// apagada, de forma que la parte viva ENCOGE hacia la izquierda segun se acerca
// el disparo. El rotulo sigue ahi, en pequeno, porque un boton que solo muestra
// numeros no dice que es lo que va a pasar dentro de medio minuto.
void SceneButton::_renderCountdown(Canvas& c, TFT_eSprite& r, uint16_t border) {
  const Theme& t = theme::active();

  const int16_t innerW = _bounds.w - ls::kBorder * 2;
  const int16_t innerH = _bounds.h - ls::kBorder * 2;
  const uint16_t live = t.sceneBackground[_index];
  const uint16_t spent = darken(live, 60);

  r.fillSmoothRoundRect(ls::kBorder, ls::kBorder, innerW, innerH, ls::kInnerRadius, spent, border);

  if (_barW >= ls::kBarMinW) {
    // El radio se recorta a la mitad del ancho restante: con la barra casi
    // agotada, un radio mayor que su mitad no redondea, dibuja basura.
    const int16_t half = _barW / 2;
    const int16_t rad = half < ls::kInnerRadius ? half : ls::kInnerRadius;
    r.fillSmoothRoundRect(ls::kBorder, ls::kBorder, _barW, innerH, rad, live, spent);
  }

  // Texto en modo transparente: con el color de frente IGUAL al de fondo,
  // TFT_eSprite::drawGlyph lee el pixel de debajo para mezclar el antialiasing
  // (Sprite.cpp:2419) en vez de hacerlo contra un color fijo. Es lo unico que
  // sale bien encima de una frontera de dos colores como esta barra.
  //
  // C_BASELINE y no CC_DATUM: ver el porque en Layout.h, junto a las constantes.
  r.setTextDatum(C_BASELINE);
  r.setTextColor(t.buttonsForeground, t.buttonsForeground);

  c.setFont(fonts::Tiny8);
  r.drawString(scenes::scene(_index).label, _bounds.w / 2, ls::kCountLabelBaseline);

  char buf[8];
  formatMS(_shownSecs, buf, sizeof(buf));
  c.setFont(fonts::Body20);
  r.drawString(buf, _bounds.w / 2, ls::kCountTimeBaseline);
}
