#include "ui/Painters.h"

#include <math.h>

#include "core/Canvas.h"
#include "core/Cluster.h"

namespace paint {
namespace {

constexpr float kDeg2Rad = 0.017453292519943295f;

// Convencion de angulos: grados medidos desde las 12 en punto y creciendo en
// sentido horario. Es la orientacion natural para un cuentakilometros.
inline void polar(int16_t cx, int16_t cy, float r, float deg, float& x, float& y) {
  const float a = deg * kDeg2Rad;
  x = cx + r * sinf(a);
  y = cy - r * cosf(a);
}

// --- Piezas comunes de los testigos ---------------------------------------

// Media elipse con la parte plana a la izquierda: el cuerpo del faro.
void headlampBody(TFT_eSprite& g, int16_t cx, int16_t cy, uint16_t color) {
  for (int16_t dy = -9; dy <= 9; ++dy) {
    // x = a * sqrt(1 - (y/b)^2), con a = 11 y b = 9.
    const float k = 1.0f - float(dy * dy) / 81.0f;
    const int16_t half = int16_t(11.0f * sqrtf(k > 0 ? k : 0));
    g.drawFastHLine(cx - 8, cy + dy, half + 8, color);
  }
}

// Los tres rayos del faro. `slope` 0 = rectos (largas), 1 = caidos (cruce).
void headlampRays(TFT_eSprite& g, int16_t cx, int16_t cy, uint16_t color, int8_t slope,
                  uint16_t bg) {
  for (int8_t i = -1; i <= 1; ++i) {
    const int16_t y0 = cy + i * 7;
    const int16_t x0 = cx + 6;
    const int16_t y1 = y0 + slope * 4;
    g.drawWideLine(x0, y0, x0 + 9, y1, 2.0f, color, bg);
  }
}

// Circulo hueco con un signo de admiracion dentro: base de los avisos.
void warningCircle(TFT_eSprite& g, int16_t cx, int16_t cy, int16_t r, uint16_t color,
                   uint16_t bg) {
  g.drawSmoothArc(cx, cy, r, r - 3, 0, 360, color, bg);
  g.fillRect(cx - 1, cy - r + 6, 3, r - 3, color);
  g.fillRect(cx - 1, cy + r - 8, 3, 3, color);
}

// Dos parentesis a los lados, como en los testigos de freno de la ISO.
void brackets(TFT_eSprite& g, int16_t cx, int16_t cy, int16_t r, uint16_t color, uint16_t bg) {
  g.drawSmoothArc(cx, cy, r + 6, r + 4, 210, 330, color, bg);
  g.drawSmoothArc(cx, cy, r + 6, r + 4, 30, 150, color, bg);
}

void drawLetter(TFT_eSprite& g, int16_t cx, int16_t cy, const char* text, uint16_t color,
                uint16_t bg) {
  canvas.setFont(fonts::Label20);
  g.setTextDatum(CC_DATUM);
  g.setTextColor(color, bg);
  g.drawString(text, cx, cy - fonts::Label20.baselineFix);
}

}  // namespace

void tellTale(TFT_eSprite& g, int16_t cx, int16_t cy, TellTale id, uint16_t color, uint16_t bg) {
  switch (id) {
    case TellTale::BlinkLeft:
      g.fillTriangle(cx - 11, cy, cx + 1, cy - 10, cx + 1, cy + 10, color);
      g.fillRect(cx + 1, cy - 4, 9, 9, color);
      break;

    case TellTale::BlinkRight:
      g.fillTriangle(cx + 11, cy, cx - 1, cy - 10, cx - 1, cy + 10, color);
      g.fillRect(cx - 10, cy - 4, 9, 9, color);
      break;

    case TellTale::LowBeam:
      headlampBody(g, cx - 4, cy, color);
      headlampRays(g, cx - 4, cy, color, 1, bg);
      break;

    case TellTale::HighBeam:
      headlampBody(g, cx - 4, cy, color);
      headlampRays(g, cx - 4, cy, color, 0, bg);
      break;

    case TellTale::Beacon:
      // Cupula sobre una base, con dos destellos a los lados.
      g.drawSmoothArc(cx, cy + 4, 9, 6, 270, 450, color, bg);
      g.fillRect(cx - 11, cy + 4, 22, 4, color);
      g.drawWideLine(cx - 13, cy - 6, cx - 9, cy - 9, 2.0f, color, bg);
      g.drawWideLine(cx + 13, cy - 6, cx + 9, cy - 9, 2.0f, color, bg);
      break;

    case TellTale::AirPressure:
      warningCircle(g, cx, cy, 12, color, bg);
      break;

    case TellTale::BrakeLights:
      warningCircle(g, cx, cy, 10, color, bg);
      brackets(g, cx, cy, 10, color, bg);
      break;

    case TellTale::ParkBrake:
      g.drawSmoothArc(cx, cy, 10, 7, 0, 360, color, bg);
      brackets(g, cx, cy, 10, color, bg);
      drawLetter(g, cx, cy, "P", color, bg);
      break;

    case TellTale::FuelWarn: {
      // Surtidor: cuerpo, visor y manguera.
      g.fillRect(cx - 10, cy - 11, 12, 22, color);
      g.fillRect(cx - 8, cy - 9, 8, 6, bg);
      g.drawWideLine(cx + 2, cy - 6, cx + 7, cy - 6, 2.0f, color, bg);
      g.drawWideLine(cx + 7, cy - 6, cx + 7, cy + 6, 2.0f, color, bg);
      g.fillRect(cx + 5, cy + 6, 5, 4, color);
      break;
    }

    case TellTale::Cruise:
      g.drawSmoothArc(cx, cy, 12, 9, 210, 510, color, bg);
      // Aguja apuntando arriba a la derecha, como un crucero fijado.
      g.drawWideLine(cx, cy, cx + 7, cy - 7, 2.0f, color, bg);
      break;
  }
}

void barGauge(TFT_eSprite& g, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t pct, uint16_t on,
              uint16_t off, uint16_t bg, uint8_t redlinePct, uint16_t redline) {
  constexpr int16_t kGap = 2;
  const int16_t count = w / 8;
  if (count <= 0) return;
  const int16_t segW = (w - (count - 1) * kGap) / count;
  const int16_t lit = int16_t((int32_t(pct) * count + 50) / 100);

  for (int16_t i = 0; i < count; ++i) {
    const uint8_t segPct = uint8_t((int32_t(i) * 100) / count);
    uint16_t c = off;
    if (i < lit) c = (segPct >= redlinePct) ? redline : on;
    else if (segPct >= redlinePct) c = cluster::darken(redline, 30);
    g.fillSmoothRoundRect(x + i * (segW + kGap), y, segW, h, 2, c, bg);
  }
}

void segmentedArc(TFT_eSprite& g, int16_t cx, int16_t cy, int16_t rOuter, int16_t rInner,
                  int16_t segments, int16_t filled, int16_t startDeg, int16_t spanDeg, uint16_t on,
                  uint16_t off, uint16_t head, uint16_t bg) {
  if (segments <= 1) return;
  // Se deja un hueco entre segmentos: el paso angular efectivo es algo menor
  // que el reparto exacto, y eso da el aspecto de barra segmentada.
  const float step = float(spanDeg) / float(segments - 1);

  for (int16_t i = 0; i < segments; ++i) {
    const float deg = startDeg + step * i;
    float x0, y0, x1, y1;
    polar(cx, cy, rInner, deg, x0, y0);
    polar(cx, cy, rOuter, deg, x1, y1);

    uint16_t c = off;
    if (i < filled) c = on;
    if (i == filled - 1) c = head;

    // El grosor crece un poco hacia el final de la escala para que el arco no
    // se vea raleado en la parte alta.
    const float wd = 4.0f + 1.5f * float(i) / float(segments);
    g.drawWideLine(x0, y0, x1, y1, wd, c, bg);
  }
}

void valueRow(TFT_eSprite& g, int16_t x, int16_t y, int16_t w, int16_t h, const char* longLabel,
              const char* shortLabel, const char* value, const char* unit, const FontDef& valueFont,
              uint16_t valueColor, uint16_t labelColor, uint16_t bg) {
  constexpr int16_t kPad = 6;
  constexpr int16_t kGap = 6;
  const int16_t midY = int16_t(y + h / 2);
  int16_t right = int16_t(x + w - kPad);

  // 1) La unidad, pegada a la derecha.
  if (unit != nullptr && unit[0] != '\0') {
    canvas.setFont(fonts::Small16);
    g.setTextDatum(ML_DATUM);
    g.setTextColor(labelColor, bg);
    const int16_t uw = g.textWidth(unit);
    g.drawString(unit, int16_t(right - uw), int16_t(midY - fonts::Small16.baselineFix / 2));
    right = int16_t(right - uw - 3);
  }

  // 2) El valor, a su izquierda.
  const bool hasValue = value != nullptr && value[0] != '\0';
  canvas.setFont(valueFont);
  g.setTextDatum(MR_DATUM);
  g.setTextColor(hasValue ? valueColor : cluster::kTextFaint, bg);
  const char* shown = hasValue ? value : "---";
  const int16_t vw = g.textWidth(shown);
  g.drawString(shown, right, int16_t(midY - valueFont.baselineFix / 2));

  // 3) Lo que sobre decide que etiqueta cabe.
  const int16_t avail = int16_t(right - vw - kGap - (x + kPad));
  canvas.setFont(fonts::Small16);
  const char* labelText = nullptr;
  if (longLabel != nullptr && g.textWidth(longLabel) <= avail) {
    labelText = longLabel;
  } else if (shortLabel != nullptr && g.textWidth(shortLabel) <= avail) {
    labelText = shortLabel;
  }
  if (labelText != nullptr) {
    g.setTextDatum(ML_DATUM);
    g.setTextColor(labelColor, bg);
    g.drawString(labelText, int16_t(x + kPad), int16_t(midY - fonts::Small16.baselineFix / 2));
  }
}

void pill(TFT_eSprite& g, int16_t x, int16_t y, int16_t w, int16_t h, const char* longLabel,
          const char* shortLabel, const char* value, uint16_t accent, uint16_t bg) {
  g.fillSmoothRoundRect(x, y, w, h, 6, cluster::kPanel, bg);
  // El contenido se sube 3 px respecto al centro geometrico: rubik-24 asienta
  // sus glifos por debajo de la linea que asume el datum vertical de TFT_eSPI y
  // el numero se veia caido dentro de la pastilla.
  valueRow(g, x, int16_t(y - 3), w, h, longLabel, shortLabel, value, nullptr, fonts::Value24,
           accent, cluster::kTextDim, cluster::kPanel);
}

void gearBox(TFT_eSprite& g, int16_t x, int16_t y, int16_t w, int16_t h, const char* gear,
             const FontDef& font, uint16_t accent, uint16_t bg) {
  g.fillSmoothRoundRect(x, y, w, h, 8, cluster::kPanel, bg);
  g.drawSmoothRoundRect(x, y, 8, 7, w - 1, h - 1, cluster::kPanelEdge, cluster::kPanel);

  canvas.setFont(font);
  g.setTextDatum(CC_DATUM);
  g.setTextColor(accent, cluster::kPanel);
  g.drawString(gear, x + w / 2, y + h / 2 - font.baselineFix);
}

void speedSign(TFT_eSprite& g, int16_t cx, int16_t cy, int16_t r, int16_t ring, const char* value,
               uint16_t ringColor, uint16_t face, uint16_t textColor, uint16_t bg) {
  g.fillSmoothCircle(cx, cy, r, ringColor, bg);
  g.fillSmoothCircle(cx, cy, r - ring, face, ringColor);

  canvas.setFont(fonts::Value24);
  g.setTextDatum(CC_DATUM);
  const bool hasValue = value != nullptr && value[0] != '\0';
  g.setTextColor(hasValue ? textColor : cluster::kTextFaint, face);
  g.drawString(hasValue ? value : "--", cx, cy - fonts::Value24.baselineFix);
}

void label(TFT_eSprite& g, int16_t x, int16_t y, const char* text, uint16_t color, uint16_t bg,
           uint8_t datum) {
  canvas.setFont(fonts::Small16);
  g.setTextDatum(datum);
  g.setTextColor(color, bg);
  g.drawString(text, x, y - fonts::Small16.baselineFix);
}

}  // namespace paint
