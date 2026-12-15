#include "ui/Pages.h"

#include <stdio.h>

#include "Defaults.h"
#include "Layout.h"
#include "core/Fonts.h"
#include "core/Cluster.h"
#include "ui/Banded.h"
#include "ui/Painters.h"

namespace pages {
namespace {

using paint::TellTale;

// ---- Formato --------------------------------------------------------------

// `zeroText` es lo que se pinta cuando el valor es 0 y eso significa "apagado"
// (crucero) o "desconocido" (limite), no un cero real.
const char* fmtU(char* buf, size_t n, uint16_t v, bool dead, const char* zeroText = nullptr) {
  if (dead) {
    snprintf(buf, n, "--");
  } else if (v == 0 && zeroText != nullptr) {
    snprintf(buf, n, "%s", zeroText);
  } else {
    snprintf(buf, n, "%u", v);
  }
  return buf;
}

const char* fmtHhMm(char* buf, size_t n, uint16_t minutes, bool dead) {
  if (dead || minutes == kNoValue) {
    snprintf(buf, n, "--:--");
  } else {
    snprintf(buf, n, "%u:%02u", minutes / 60, minutes % 60);
  }
  return buf;
}

const char* unitSpeed() { return "km/h"; }
const char* unitDist() { return "km"; }

const char* fuelLabel(const DashView& v) {
  return (v.s != nullptr && v.s->isEV) ? "BATERIA" : "DIESEL";
}

// ---- Testigos -------------------------------------------------------------

struct TellState {
  TellTale id;
  bool on;
  uint16_t color;
};

TellState tellState(int i, const DashView& v) {
  const Ets2State& s = *v.s;

  // Con el enlace muerto se apagan todos. Dejar el freno de mano o el crucero
  // encendidos cuando ya no llegan datos es la clase de mentira que hace
  // desconfiar del tablero entero.
  const bool live = !v.stale;

  switch (i) {
    case 0: return {TellTale::BlinkLeft, live && s.blinkLeft && v.blinkOn, cluster::kGreen};
    case 1: return {TellTale::LowBeam, live && s.lowBeam, cluster::kGreen};
    case 2: return {TellTale::HighBeam, live && s.highBeam, cluster::kBlue};
    case 3: return {TellTale::Beacon, live && s.beacon && v.blinkOn, cluster::kAmber};
    case 4:
      if (live && s.airEmerg) return {TellTale::AirPressure, v.alertOn, cluster::kRed};
      return {TellTale::AirPressure, live && s.airWarn, cluster::kAmber};
    case 5: return {TellTale::BrakeLights, live && s.brakeLights, cluster::kRed};
    case 6: return {TellTale::ParkBrake, live && s.parkBrake, cluster::kRed};
    case 7: return {TellTale::FuelWarn, live && s.fuelWarn && v.alertOn, cluster::kAmber};
    case 8: return {TellTale::Cruise, live && s.cruise > 0, cluster::kGreen};
    default: return {TellTale::BlinkRight, live && s.blinkRight && v.blinkOn, cluster::kGreen};
  }
}

void renderTellTale(Canvas& c, const DashView& v, int i) {
  namespace lt = layout::tell;
  const TellState t = tellState(i, v);
  TFT_eSprite& g = c.open(lt::x(i), lt::kY, lt::kSize, lt::kSize, cluster::kBg);
  paint::tellTale(g, lt::kSize / 2, lt::kSize / 2, t.id, t.on ? t.color : cluster::kTrack,
                  cluster::kBg);
  c.commit();
}

// ---- Franjas comunes ------------------------------------------------------

const char* linkText(LinkState l) {
  switch (l) {
    case LinkState::NoWifi: return "SIN WIFI";
    case LinkState::ServerDown: return "SIN SERVIDOR";
    case LinkState::GameOff: return "ETS2 CERRADO";
    case LinkState::Paused: return "PAUSA";
    case LinkState::Driving: return "";
    default: return "INICIANDO";
  }
}

void renderNavLeft(Canvas& c, const DashView& v) {
  namespace ln = layout::nav;
  TFT_eSprite& g = c.open(ln::kLeftX, ln::kY, ln::kHalfW, ln::kH, cluster::kBg);

  // Cuando no hay enlace, decirlo es mas util que pintar una distancia
  // congelada que parece buena.
  const char* status = linkText(v.link);
  if (status[0] != '\0') {
    paint::valueRow(g, 0, 0, ln::kHalfW, ln::kH, nullptr, nullptr, status, nullptr,
                    fonts::Label20, v.link == LinkState::Paused ? cluster::kAmber : cluster::kRed,
                    cluster::kTextDim, cluster::kBg);
  } else {
    char buf[12];
    fmtU(buf, sizeof(buf), v.s->etaDist, v.dead);
    paint::valueRow(g, 0, 0, ln::kHalfW, ln::kH, "RUTA", nullptr, buf, unitDist(), fonts::Value24,
                    cluster::kText, cluster::kTextDim, cluster::kBg);
  }
  c.commit();
}

void renderNavRight(Canvas& c, const DashView& v) {
  namespace ln = layout::nav;
  // Se descuenta el hueco reservado a los puntos de pagina, que viven en el
  // extremo derecho de esta misma franja.
  const int16_t w = int16_t(ln::kHalfW - layout::pager::kReserve);
  TFT_eSprite& g = c.open(ln::kRightX, ln::kY, w, ln::kH, cluster::kBg);

  char buf[12];
  fmtHhMm(buf, sizeof(buf), v.s->etaMin, v.dead);
  paint::valueRow(g, 0, 0, w, ln::kH, "ETA", nullptr, buf, nullptr, fonts::Value24, cluster::kText,
                  cluster::kTextDim, cluster::kBg);
  c.commit();
}

void renderPager(Canvas& c, uint8_t page) {
  namespace lp = layout::pager;
  TFT_eSprite& g = c.open(lp::kX, lp::kY, lp::kW, lp::kH, cluster::kBg);
  for (int i = 0; i < lp::kCount; ++i) {
    const int16_t cx = int16_t(lp::kPitch / 2 + i * lp::kPitch);
    g.fillSmoothCircle(cx, int16_t(lp::kH / 2), lp::kDotR,
                       i == page ? cluster::kAmber : cluster::kTrack, cluster::kBg);
  }
  c.commit();
}

// Marco rojo del nivel 3 de exceso. Las tiras horizontales miden 480 px, mas
// que el sprite, asi que se parten en dos.
void renderFrame(Canvas& c, const DashView& v) {
  // Canvas::open ya rellena la region con el color de fondo que se le pasa, asi
  // que basta con abrir y confirmar: el dibujante va vacio.
  auto fill = [](TFT_eSprite&, int16_t) {};

  const uint16_t col = (v.overLevel >= 3 && v.alertOn) ? cluster::kRed : cluster::kBg;
  constexpr int16_t f = layout::alert::kFrame;
  constexpr int16_t half = layout::kScreenW / 2;
  constexpr int16_t sideH = layout::kScreenH - 2 * f;

  for (int16_t i = 0; i < 2; ++i) {
    c.open(int16_t(i * half), 0, half, f, col);
    c.commit();
    c.open(int16_t(i * half), int16_t(layout::kScreenH - f), half, f, col);
    c.commit();
  }
  bandedRegion(c, 0, f, f, sideH, col, fill);
  bandedRegion(c, int16_t(layout::kScreenW - f), f, f, sideH, col, fill);
}

// ---- Piezas compartidas por las paginas -----------------------------------

uint16_t speedColor(const DashView& v) {
  if (v.dead) return cluster::kTextFaint;
  if (v.overLevel >= 2 && v.alertOn) return cluster::kRed;
  return cluster::kText;
}

// Barra con etiqueta encima: "RPM 1450" + barra. La usan las tres paginas.
void renderLabeledBar(Canvas& c, int16_t x, int16_t y, int16_t w, int16_t h, const char* labelText,
                      const char* value, uint8_t pct, uint16_t on, uint16_t bg, uint8_t redlinePct,
                      uint16_t redline) {
  TFT_eSprite& g = c.open(x, y, w, h, bg);

  // Por debajo de 32 px no caben la fila de texto y una barra decente: se
  // renuncia al rotulo y la barra ocupa la caja entera. Sin esta guarda, en la
  // pagina de viaje la barra quedaba en 6 px y el rotulo se le encimaba.
  // La fila de texto ocupa unos 18 px (roboto-16); se descuentan 22 para que el
  // valor no roce el borde superior de la barra.
  const bool compact = h < 32;
  const int16_t barH = compact ? h : min<int16_t>(int16_t(h - 22), 20);

  if (!compact) {
    paint::label(g, 2, 2, labelText, cluster::kTextDim, bg);
    if (value != nullptr) {
      c.setFont(fonts::Small16);
      g.setTextDatum(TR_DATUM);
      g.setTextColor(cluster::kText, bg);
      g.drawString(value, int16_t(w - 2), int16_t(2 - fonts::Small16.baselineFix));
    }
  }

  paint::barGauge(g, 2, int16_t(h - barH), int16_t(w - 4), barH, pct, on, cluster::kTrack, bg,
                  redlinePct, redline);
  c.commit();
}

void renderRpm(Canvas& c, const DashView& v, int16_t x, int16_t y, int16_t w, int16_t h) {
  char buf[12];
  fmtU(buf, sizeof(buf), v.rpmShown, v.dead);
  renderLabeledBar(c, x, y, w, h, "RPM", buf, v.rpmPct, cluster::kRpm, cluster::kBg,
                   defaults::kRedlinePct, cluster::kRpmRedline);
}

void renderFuel(Canvas& c, const DashView& v, int16_t x, int16_t y, int16_t w, int16_t h) {
  char buf[12];
  if (v.dead) {
    snprintf(buf, sizeof(buf), "--");
  } else {
    snprintf(buf, sizeof(buf), "%u%%", v.s->fuelPct);
  }
  const bool low = !v.dead && v.s->fuelWarn;
  renderLabeledBar(c, x, y, w, h, fuelLabel(v), buf, v.dead ? 0 : v.s->fuelPct,
                   low ? cluster::kFuelLow : cluster::kFuel, cluster::kBg, 101, 0);
}

// `withLabel` false cuando la caja va pegada a la barra de combustible: alli el
// contexto ya se entiende y el "km" basta para saber que es.
void renderRange(Canvas& c, const DashView& v, int16_t x, int16_t y, int16_t w, int16_t h,
                 bool withLabel = true) {
  char buf[12];
  // 0 aqui no es "cero kilometros de autonomia", es "todavia no se sabe": el
  // consumo medio del juego vale 0 hasta que llevas unos kilometros hechos, y
  // pintar un cero rotundo con el deposito lleno parece una averia.
  fmtU(buf, sizeof(buf), v.s->fuelRange, v.dead, "--");
  TFT_eSprite& g = c.open(x, y, w, h, cluster::kBg);
  paint::valueRow(g, 0, 0, w, h, withLabel ? "AUTONOMIA" : nullptr, withLabel ? "AUT." : nullptr,
                  buf, unitDist(), fonts::Value24, cluster::kText, cluster::kTextDim,
                  cluster::kBg);
  c.commit();
}

void renderGear(Canvas& c, const DashView& v, int16_t x, int16_t y, int16_t w, int16_t h,
                const FontDef& font) {
  char buf[4];
  const char* text = v.dead ? "-" : gearLabel(v.s->gear, buf, sizeof(buf));
  const uint16_t col = (!v.dead && v.s->gear < 0) ? cluster::kAmber : cluster::kText;
  TFT_eSprite& g = c.open(x, y, w, h, cluster::kBg);
  paint::gearBox(g, 0, 0, w, h, text, font, col, cluster::kBg);
  c.commit();
}

void renderPill(Canvas& c, const DashView& v, int16_t x, int16_t y, int16_t w, int16_t h,
                const char* longLabel, const char* shortLabel, uint16_t value, uint16_t accent) {
  char buf[12];
  fmtU(buf, sizeof(buf), value, v.dead, "---");
  TFT_eSprite& g = c.open(x, y, w, h, cluster::kBg);
  paint::pill(g, 0, 0, w, h, longLabel, shortLabel, buf, accent, cluster::kBg);
  c.commit();
}

// ---- Pagina 1: arco segmentado -------------------------------------------

int16_t arcFilled(const DashView& v) {
  namespace lp = layout::p1;
  const uint32_t scaled =
      uint32_t(v.speedShown) * lp::kArcSegments / lp::kSpeedFullScale;
  return int16_t(min<uint32_t>(scaled, lp::kArcSegments));
}

// Dibuja la cifra de velocidad y su unidad. `dy` desplaza para el banding.
void drawSpeedNumber(TFT_eSprite& g, int16_t dy, const DashView& v, int16_t cx, int16_t baselineY,
                     int16_t unitY, const FontDef& font) {
  char buf[8];
  fmtU(buf, sizeof(buf), v.dead ? 0 : v.s->speed, v.dead);

  canvas.setFont(font);
  g.setTextDatum(BC_DATUM);
  g.setTextColor(speedColor(v), cluster::kBg);
  g.drawString(buf, cx, int16_t(baselineY + dy));

  paint::label(g, cx, int16_t(unitY + dy), unitSpeed(), cluster::kTextDim, cluster::kBg, TC_DATUM);
}

void renderGauges(Canvas& c, const DashView& v, uint32_t zones) {
  namespace lp = layout::p1;

  if (zones & zone::kArc) {
    // El arco entero por bandas (~10 ms). Solo cuando cambia el segmento
    // encendido, no en cada muestra de velocidad.
    const int16_t filled = arcFilled(v);
    bandedRegion(c, lp::kArcX, lp::kArcY, lp::kArcW, lp::kArcH, cluster::kBg,
                 [&](TFT_eSprite& g, int16_t dy) {
                   paint::segmentedArc(g, int16_t(lp::kArcCx - lp::kArcX),
                                       int16_t(lp::kArcCy - lp::kArcY + dy), lp::kArcOuter,
                                       lp::kArcInner, lp::kArcSegments, filled, lp::kArcStartDeg,
                                       lp::kArcSpanDeg, cluster::kSpeedArc, cluster::kTrack,
                                       cluster::kSpeedArcHead, cluster::kBg);
                   drawSpeedNumber(g, dy, v, int16_t(lp::kArcCx - lp::kArcX),
                                   int16_t(lp::kNumBaselineY - lp::kArcY),
                                   int16_t(lp::kUnitY - lp::kArcY), fonts::Speed72);
                 });
  } else if (zones & zone::kSpeed) {
    // Solo la cifra (~1,5 ms): cabe entera en una banda.
    TFT_eSprite& g = c.open(lp::kNumX, lp::kNumY, lp::kNumW, lp::kNumH, cluster::kBg);
    char buf[8];
    fmtU(buf, sizeof(buf), v.dead ? 0 : v.s->speed, v.dead);
    c.setFont(fonts::Speed72);
    g.setTextDatum(BC_DATUM);
    g.setTextColor(speedColor(v), cluster::kBg);
    g.drawString(buf, int16_t(lp::kNumW / 2), int16_t(lp::kNumBaselineY - lp::kNumY));
    c.commit();
  }

  if (zones & zone::kRpm) renderRpm(c, v, lp::kRpmX, lp::kRpmY, lp::kRpmW, lp::kRpmH);
  if (zones & zone::kGear)
    renderGear(c, v, lp::kGearX, lp::kGearY, lp::kGearW, lp::kGearH, fonts::Gear48);
  if (zones & zone::kCruise)
    renderPill(c, v, lp::kCruiseX, lp::kCruiseY, lp::kPillW, lp::kPillH, "CRUCERO", "CC",
               v.s->cruise, cluster::kCruise);
  if (zones & zone::kLimit)
    renderPill(c, v, lp::kLimitX, lp::kLimitY, lp::kPillW, lp::kPillH, "LIMITE", "LIM", v.s->limit,
               (v.overLevel >= 1 && v.alertOn) ? cluster::kRed : cluster::kText);
  if (zones & zone::kFuel) renderFuel(c, v, lp::kFuelX, lp::kFuelY, lp::kFuelW, lp::kFuelH);
  if (zones & zone::kRange) renderRange(c, v, lp::kRangeX, lp::kRangeY, lp::kRangeW, lp::kRangeH);
}

// ---- Pagina 2: cifra gigante ---------------------------------------------

void renderDigital(Canvas& c, const DashView& v, uint32_t zones) {
  namespace lp = layout::p2;

  if (zones & (zone::kSpeed | zone::kArc)) {
    bandedRegion(c, lp::kSpeedX, lp::kSpeedY, lp::kSpeedW, lp::kSpeedH, cluster::kBg,
                 [&](TFT_eSprite& g, int16_t dy) {
                   char buf[8];
                   fmtU(buf, sizeof(buf), v.dead ? 0 : v.s->speed, v.dead);
                   canvas.setFont(fonts::Speed96);
                   g.setTextDatum(BC_DATUM);
                   g.setTextColor(speedColor(v), cluster::kBg);
                   g.drawString(buf, int16_t(lp::kSpeedW / 2), int16_t(lp::kSpeedBaseline + dy));
                   paint::label(g, int16_t(lp::kSpeedW / 2), int16_t(lp::kSpeedBaseline + 4 + dy),
                                unitSpeed(), cluster::kTextDim, cluster::kBg, TC_DATUM);
                 });
  }

  if (zones & zone::kRpm) renderRpm(c, v, lp::kRpmX, lp::kRpmY, lp::kRpmW, lp::kRpmH);

  if (zones & zone::kCruise) {
    TFT_eSprite& g = c.open(lp::kCruiseX, lp::kCruiseY, lp::kCruiseW, lp::kCruiseH, cluster::kBg);
    char buf[12];
    fmtU(buf, sizeof(buf), v.s->cruise, v.dead, "---");
    g.fillSmoothRoundRect(0, 0, lp::kCruiseW, lp::kCruiseH, 8, cluster::kPanel, cluster::kBg);
    paint::label(g, int16_t(lp::kCruiseW / 2), 8, "CRUCERO", cluster::kTextDim, cluster::kPanel,
                 TC_DATUM);
    c.setFont(fonts::Value24);
    g.setTextDatum(TC_DATUM);
    g.setTextColor(v.s->cruise > 0 ? cluster::kCruise : cluster::kTextFaint, cluster::kPanel);
    g.drawString(buf, int16_t(lp::kCruiseW / 2), int16_t(28 - fonts::Value24.baselineFix));
    c.commit();
  }

  if (zones & zone::kLimit) {
    const bool blinking = v.overLevel >= 1 && v.alertOn;
    bandedRegion(c, lp::kSignX, lp::kSignY, lp::kSignW, lp::kSignH, cluster::kBg,
                 [&](TFT_eSprite& g, int16_t dy) {
                   char buf[12];
                   fmtU(buf, sizeof(buf), v.s->limit, v.dead, "");
                   paint::speedSign(g, int16_t(lp::kSignCx - lp::kSignX),
                                    int16_t(lp::kSignCy - lp::kSignY + dy), lp::kSignR,
                                    lp::kSignRing, buf, blinking ? cluster::kRed : cluster::kWhite,
                                    cluster::kPanel, cluster::kText, cluster::kBg);
                 });
  }

  if (zones & zone::kGear)
    renderGear(c, v, lp::kGearX, lp::kGearY, lp::kGearW, lp::kGearH, fonts::Gear48);
  if (zones & zone::kFuel) renderFuel(c, v, lp::kFuelX, lp::kFuelY, lp::kFuelW, lp::kFuelH);
  if (zones & zone::kRange)
    renderRange(c, v, lp::kRangeX, lp::kRangeY, lp::kRangeW, lp::kRangeH, false);
}

// ---- Pagina 3: navegacion protagonista ------------------------------------

void renderTrip(Canvas& c, const DashView& v, uint32_t zones) {
  namespace lp = layout::p3;

  if (zones & zone::kEta) {
    bandedRegion(c, lp::kEtaX, lp::kEtaY, lp::kEtaW, lp::kEtaH, cluster::kBg,
                 [&](TFT_eSprite& g, int16_t dy) {
                   paint::label(g, 2, int16_t(2 + dy), "TIEMPO RESTANTE", cluster::kTextDim,
                                cluster::kBg);
                   char buf[12];
                   fmtHhMm(buf, sizeof(buf), v.s->etaMin, v.dead);
                   canvas.setFont(fonts::Speed96);
                   g.setTextDatum(BL_DATUM);
                   g.setTextColor(cluster::kText, cluster::kBg);
                   g.drawString(buf, 4, int16_t(lp::kEtaH - 4 + dy));
                 });
  }

  if (zones & zone::kDist) {
    bandedRegion(c, lp::kDistX, lp::kDistY, lp::kDistW, lp::kDistH, cluster::kBg,
                 [&](TFT_eSprite& g, int16_t dy) {
                   paint::label(g, 2, int16_t(2 + dy), "DISTANCIA", cluster::kTextDim, cluster::kBg);
                   char buf[12];
                   fmtU(buf, sizeof(buf), v.s->etaDist, v.dead);
                   canvas.setFont(fonts::Speed72);
                   g.setTextDatum(BL_DATUM);
                   g.setTextColor(cluster::kText, cluster::kBg);
                   g.drawString(buf, 4, int16_t(lp::kDistH - 4 + dy));
                   paint::label(g, int16_t(lp::kDistW - 4), int16_t(lp::kDistH - 14 + dy),
                                unitDist(), cluster::kTextDim, cluster::kBg, TR_DATUM);
                 });
  }

  if (zones & (zone::kSpeed | zone::kArc)) {
    bandedRegion(c, lp::kSpeedX, lp::kSpeedY, lp::kSpeedW, lp::kSpeedH, cluster::kBg,
                 [&](TFT_eSprite& g, int16_t dy) {
                   drawSpeedNumber(g, dy, v, int16_t(lp::kSpeedW / 2), lp::kSpeedBaseline,
                                   int16_t(lp::kSpeedBaseline + 4), fonts::Speed72);
                 });
  }

  if (zones & zone::kCruise)
    renderPill(c, v, lp::kCruiseX, lp::kCruiseY, lp::kPillW, lp::kPillH, "CRUCERO", "CC", v.s->cruise,
               cluster::kCruise);
  if (zones & zone::kLimit)
    renderPill(c, v, lp::kLimitX, lp::kLimitY, lp::kPillW, lp::kPillH, "LIMITE", "LIM", v.s->limit,
               (v.overLevel >= 1 && v.alertOn) ? cluster::kRed : cluster::kText);

  // Aqui la barra de combustible muestra la AUTONOMIA como valor, no el
  // porcentaje: en esta pagina es el dato de viaje que importa, y en 150 px no
  // caben las dos cajas.
  if (zones & (zone::kFuel | zone::kRange)) {
    char buf[16];
    // fuelRange 0 no es "cero kilometros", es "todavia no se sabe": el consumo
    // medio del juego vale 0 hasta que llevas unos kilometros hechos.
    if (v.dead || v.s->fuelRange == 0) {
      snprintf(buf, sizeof(buf), "--");
    } else {
      snprintf(buf, sizeof(buf), "%u %s", v.s->fuelRange, unitDist());
    }
    renderLabeledBar(c, lp::kFuelX, lp::kFuelY, lp::kFuelW, lp::kFuelH, fuelLabel(v), buf,
                     v.dead ? 0 : v.s->fuelPct,
                     (!v.dead && v.s->fuelWarn) ? cluster::kFuelLow : cluster::kFuel, cluster::kBg, 101,
                     0);
  }

  if (zones & zone::kRpm) renderRpm(c, v, lp::kRpmX, lp::kRpmY, lp::kRpmW, lp::kRpmH);
}

}  // namespace

const char* name(uint8_t page) {
  switch (page) {
    case kGauges: return "AGUJA";
    case kDigital: return "DIGITAL";
    default: return "VIAJE";
  }
}

void render(uint8_t page, Canvas& c, const DashView& v, uint32_t zones) {
  if (v.s == nullptr) return;

  if (zones & zone::kNavLeft) renderNavLeft(c, v);
  if (zones & zone::kNavRight) renderNavRight(c, v);
  if (zones & zone::kPager) renderPager(c, page);
  if (zones & zone::kFrame) renderFrame(c, v);

  switch (page) {
    case kGauges: renderGauges(c, v, zones); break;
    case kDigital: renderDigital(c, v, zones); break;
    default: renderTrip(c, v, zones); break;
  }

  for (int i = 0; i < layout::tell::kCount; ++i) {
    if (zones & zone::kTell(i)) renderTellTale(c, v, i);
  }
}

uint32_t diff(uint8_t page, const Ets2State& p, const Ets2State& n) {
  uint32_t z = 0;

  if (p.speed != n.speed) z |= zone::kSpeed;
  if (p.rpm != n.rpm || p.rpmMax != n.rpmMax) z |= zone::kRpm;
  if (p.gear != n.gear) z |= zone::kGear;
  if (p.cruise != n.cruise) z |= zone::kCruise | zone::kTell(8);
  if (p.limit != n.limit) z |= zone::kLimit;
  if (p.fuelPct != n.fuelPct || p.fuelWarn != n.fuelWarn || p.isEV != n.isEV) z |= zone::kFuel;
  if (p.fuelRange != n.fuelRange) z |= zone::kRange;
  if (p.etaDist != n.etaDist) z |= zone::kNavLeft | zone::kDist;
  if (p.etaMin != n.etaMin) z |= zone::kNavRight | zone::kEta;

  if (p.blinkLeft != n.blinkLeft) z |= zone::kTell(0);
  if (p.lowBeam != n.lowBeam) z |= zone::kTell(1);
  if (p.highBeam != n.highBeam) z |= zone::kTell(2);
  if (p.beacon != n.beacon) z |= zone::kTell(3);
  if (p.airWarn != n.airWarn || p.airEmerg != n.airEmerg) z |= zone::kTell(4);
  if (p.brakeLights != n.brakeLights) z |= zone::kTell(5);
  if (p.parkBrake != n.parkBrake) z |= zone::kTell(6);
  if (p.fuelWarn != n.fuelWarn) z |= zone::kTell(7);
  if (p.blinkRight != n.blinkRight) z |= zone::kTell(9);

  // En la pagina del arco, la cifra se repinta sola salvo que cambie tambien el
  // segmento encendido; eso lo decide Dashboard, que conoce el valor suavizado.
  (void)page;
  return z;
}

}  // namespace pages
