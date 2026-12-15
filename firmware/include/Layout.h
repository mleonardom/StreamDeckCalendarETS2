// Geometria de las tres paginas del tablero. Pantalla 480x320 apaisada.
//
// Restriccion que manda todo el layout: el sprite compartido de Canvas mide
// 352x72 como mucho (50.688 B; ver Canvas.h). Es MENOS ANCHO que la pantalla,
// asi que ningun widget puede abrir una region de 480 px de ancho -- se parte
// en dos, o se dibuja por bandas de canvas.bandHeight().
//
// Las alturas de las cajas de texto NO se derivan de fontHeight(): un .vlw
// puede traer descent negativo y TFT_eSPI lo guarda en un campo sin signo, con
// lo que devuelve una altura corta y el texto sale recortado por abajo (a
// roboto-condensed-48 le devolvia 39 con digitos de 48 px). Las constantes
// kGlyph* de aqui son medidas reales sobre capturas de screenshot.py.
#pragma once

#include <Arduino.h>

namespace layout {

constexpr int16_t kScreenW = 480;
constexpr int16_t kScreenH = 320;

// Altura real de los digitos, la que reporta tools/ttf2vlw.py al generarlas.
// NO usar fontHeight(): ademas de que algunos .vlw traen el descent negativo en
// un campo sin signo, las cajas de esta pantalla hay que dimensionarlas contra
// la altura del DIGITO, no contra el avance de linea.
//
// Toda caja que contenga uno de estos numeros necesita, ademas del glifo, unos
// 18 px para su rotulo. Es la cuenta que se hace en cada region de abajo.
constexpr int16_t kGlyphSpeed96 = 96;
constexpr int16_t kGlyphSpeed72 = 73;
constexpr int16_t kGlyphGear48 = 50;
constexpr int16_t kLabelH = 18;

// ---- Franja superior: navegacion (comun a las tres paginas) ---------------
namespace nav {
constexpr int16_t kY = 0;
constexpr int16_t kH = 34;
constexpr int16_t kHalfW = 240;  // dos regiones de 240x34
constexpr int16_t kLeftX = 0;
constexpr int16_t kRightX = 240;
constexpr int16_t kPad = 8;
}  // namespace nav

// ---- Franja inferior: testigos (comun a las tres paginas) -----------------
namespace tell {
constexpr int16_t kCount = 10;
constexpr int16_t kY = 272;
constexpr int16_t kSize = 44;   // region cuadrada por testigo
constexpr int16_t kPitch = 47;
constexpr int16_t kX0 = 5;
constexpr int16_t kIconW = 32;  // bitmap 1 bpp centrado en la region
constexpr int16_t kIconH = 32;

constexpr int16_t x(int i) { return kX0 + i * kPitch; }
}  // namespace tell

// Area util entre las dos franjas.
constexpr int16_t kBodyY = 36;
constexpr int16_t kBodyH = 230;  // 36..265

// ---- Pagina 1: "Aguja" ----------------------------------------------------
namespace p1 {
// Arco segmentado de velocidad.
constexpr int16_t kArcCx = 128;
constexpr int16_t kArcCy = 154;
constexpr int16_t kArcOuter = 106;
constexpr int16_t kArcInner = 80;
constexpr int16_t kArcSegments = 48;
constexpr int16_t kArcSpanDeg = 240;    // de -120 a +120, medido desde las 12
constexpr int16_t kArcStartDeg = -120;
constexpr uint16_t kSpeedFullScale = 140;  // km/h a fondo de escala

// Caja del arco: se abre por bandas.
constexpr int16_t kArcX = kArcCx - kArcOuter - 2;  // 20
constexpr int16_t kArcY = kArcCy - kArcOuter - 2;  // 46
constexpr int16_t kArcW = 2 * (kArcOuter + 2);     // 216
constexpr int16_t kArcH = kArcW;

// Cifra y unidad dentro del arco. Es una sub-region propia para poder repintar
// solo el numero (1,5 ms) sin rehacer el arco entero por bandas (10 ms): la
// velocidad cambia mucho mas a menudo que el segmento encendido.
//
// La altura se DERIVA del glifo. Cuando era una constante suelta de 62 px para
// un digito de 73, el numero salia cortado por arriba al repintar solo esta
// region; no se notaba porque el repintado del arco lo redibujaba entero unas
// lineas mas tarde.
constexpr int16_t kNumX = 68, kNumW = 120;
constexpr int16_t kNumH = kGlyphSpeed72 + 3;  // 76
constexpr int16_t kNumY = 104;
constexpr int16_t kNumBaselineY = kNumY + kNumH - 3;  // linea base, absoluta
constexpr int16_t kUnitY = kNumBaselineY + 5;

constexpr int16_t kRpmX = 252, kRpmY = 44, kRpmW = 220, kRpmH = 44;
constexpr int16_t kGearX = 252, kGearY = 96, kGearW = 72, kGearH = 72;
constexpr int16_t kCruiseX = 336, kCruiseY = 96, kPillW = 136, kPillH = 34;
constexpr int16_t kLimitX = 336, kLimitY = 134;
constexpr int16_t kFuelX = 252, kFuelY = 178, kFuelW = 220, kFuelH = 44;
constexpr int16_t kRangeX = 252, kRangeY = 228, kRangeW = 220, kRangeH = 32;

// El numero y su unidad tienen que caber dentro del arco y dentro de su region.
static_assert(kNumBaselineY - kGlyphSpeed72 >= kNumY, "la cifra se sale de su caja por arriba");
static_assert(kUnitY + kLabelH <= kArcY + kArcH, "la unidad se sale de la caja del arco");
}  // namespace p1

// ---- Pagina 2: "Digital" --------------------------------------------------
namespace p2 {
constexpr int16_t kRpmX = 70, kRpmY = 38, kRpmW = 340, kRpmH = 38;

// Velocidad con la fuente de 96. Region mas alta que una banda: se dibuja por
// bandas con la y desplazada (ver ui/Banded.h).
//
// La altura se DERIVA del glifo mas su unidad. Con una constante suelta de 100
// px para un digito de 96 y la linea base a 22 del fondo, el numero empezaba en
// y = -18 y salia cortado por arriba.
// Bajada respecto al diseno inicial: pegada a 78 la cifra rozaba la barra de
// RPM. El hueco sale de haber suprimido la fila propia de autonomia, que ahora
// va a la derecha de la barra de combustible.
constexpr int16_t kSpeedX = 112, kSpeedY = 88, kSpeedW = 256;
constexpr int16_t kUnitGap = 22;                                  // sitio del "km/h"
constexpr int16_t kSpeedH = kGlyphSpeed96 + kUnitGap;             // 118
constexpr int16_t kSpeedBaseline = kSpeedH - kUnitGap;            // local, 96

constexpr int16_t kCruiseX = 8, kCruiseY = 96, kCruiseW = 96, kCruiseH = 60;

// Senal de limite: disco con aro, imitando una senal de trafico.
constexpr int16_t kSignCx = 424, kSignCy = 126, kSignR = 44;
constexpr int16_t kSignX = kSignCx - kSignR - 2;  // 378
constexpr int16_t kSignY = kSignCy - kSignR - 2;  // 80
constexpr int16_t kSignW = 2 * (kSignR + 2);      // 92
constexpr int16_t kSignH = kSignW;
constexpr int16_t kSignRing = 7;

// Una sola fila abajo: marcha, barra de combustible y autonomia en linea. La
// autonomia ya no tiene caja propia debajo (donde salia recortada), sino que va
// a la derecha de la barra y sin rotulo: el "km" ya dice lo que es.
constexpr int16_t kRowY = kSpeedY + kSpeedH + 6;  // 212
constexpr int16_t kRowH = 38;
constexpr int16_t kGearX = 30, kGearY = kRowY - 2, kGearW = 64, kGearH = 52;
// 38 px: por debajo de 32 renderLabeledBar renuncia al rotulo y la barra se
// queda sin el "DIESEL 62%".
constexpr int16_t kFuelX = 110, kFuelY = kRowY, kFuelW = 170, kFuelH = kRowH;
constexpr int16_t kRangeX = 288, kRangeY = kRowY, kRangeW = 184, kRangeH = kRowH;

static_assert(kSpeedBaseline - kGlyphSpeed96 >= 0, "la cifra se sale de su caja por arriba");
static_assert(kSpeedY + kSpeedH < kRowY, "la cifra pisa la fila inferior");
static_assert(kRangeY + kRangeH <= kBodyY + kBodyH, "la fila inferior se sale del cuerpo");
static_assert(kGearY + kGearH <= kBodyY + kBodyH, "la caja de marcha se sale del cuerpo");
static_assert(kFuelX + kFuelW < kRangeX, "el combustible pisa la autonomia");
}  // namespace p2

// ---- Pagina 3: "Viaje" ----------------------------------------------------
namespace p3 {
// Columna izquierda: los dos numeros grandes del viaje. Cada caja es
// kLabelH + la altura real del digito, ni un pixel menos: con 64 px para un
// glifo de 73 el numero se comia su propio rotulo.
// Encadenadas, no absolutas: la columna izquierda va justa (118 + 95 + la tira
// de RPM llenan los 230 px del cuerpo) y con valores sueltos la distancia se
// metia dentro de la barra de RPM.
constexpr int16_t kEtaX = 16, kEtaW = 290;
constexpr int16_t kEtaY = kBodyY;                       // 36
constexpr int16_t kEtaH = kLabelH + kGlyphSpeed96 + 4;  // 118

constexpr int16_t kDistX = 16, kDistW = 290;
constexpr int16_t kDistY = kEtaY + kEtaH + 6;            // 160
constexpr int16_t kDistH = kLabelH + kGlyphSpeed72 + 4;  // 95

// Tira fina de RPM al pie de la columna izquierda. Va en modo compacto (solo
// barra): en la pagina de viaje las revoluciones son informacion secundaria.
constexpr int16_t kRpmX = 16, kRpmW = 290;
constexpr int16_t kRpmY = kDistY + kDistH;                     // 255
constexpr int16_t kRpmH = kBodyY + kBodyH - kRpmY;             // 11

static_assert(kRpmH > 0, "la columna izquierda de la pagina de viaje no cabe");

// Columna derecha: la velocidad y el resto, en pila.
constexpr int16_t kSpeedX = 322, kSpeedY = 40, kSpeedW = 150;
constexpr int16_t kUnitGap = 22;                        // sitio del "km/h"
constexpr int16_t kSpeedH = kGlyphSpeed72 + kUnitGap;   // 95
constexpr int16_t kSpeedBaseline = kSpeedH - kUnitGap;  // local, 73
static_assert(kSpeedBaseline - kGlyphSpeed72 >= 0, "la cifra se sale de su caja por arriba");
constexpr int16_t kCruiseX = 322, kCruiseY = 140, kPillW = 150, kPillH = 30;
constexpr int16_t kLimitX = 322, kLimitY = 174;

// El combustible lleva la autonomia como valor del rotulo, en vez de una caja
// aparte: en 150 px de ancho no caben las dos y la autonomia es lo que se mira.
constexpr int16_t kFuelX = 322, kFuelY = 208, kFuelW = 150, kFuelH = 38;
}  // namespace p3

// ---- Alerta de exceso de velocidad ----------------------------------------
// Marco rojo en el borde. Se dibuja como cuatro tiras; las horizontales se
// parten en dos porque 480 > ancho del sprite.
namespace alert {
constexpr int16_t kFrame = 4;
}  // namespace alert

// ---- Indicador de pagina --------------------------------------------------
// Vive dentro de la franja de navegacion, en su extremo derecho. La franja
// derecha reserva este ancho para que el ETA no se le encime.
namespace pager {
constexpr int16_t kCount = 3;
constexpr int16_t kDotR = 3;
constexpr int16_t kPitch = 13;
constexpr int16_t kW = kPitch * kCount;  // 39
constexpr int16_t kH = 12;
constexpr int16_t kMargin = 6;
constexpr int16_t kX = kScreenW - kW - kMargin;  // 435
constexpr int16_t kY = 11;

// Ancho que la franja derecha debe dejar libre para no encimarse.
constexpr int16_t kReserve = kW + kMargin * 2;  // 51
}  // namespace pager

// ===========================================================================
// PERSONALIDAD DE ESCRITORIO (calendario, reloj, clima, escenas)
//
// Portada literal de MultyDeskV2/include/Layout.h, que a su vez venia de
// DeskScreenP/src/Configs.h:18-101. No comparte ninguna region con el tablero:
// las dos personalidades nunca estan en pantalla a la vez, asi que pueden
// solaparse sin problema.
// ===========================================================================

// ---- Calendario -----------------------------------------------------------
namespace cal {
constexpr int16_t kX = 3;
constexpr int16_t kY = 4;
constexpr int16_t kW = 274;
constexpr int16_t kH = 276;
constexpr int16_t kRadius = 10;

constexpr int16_t kLugW = 12;
constexpr int16_t kLugH = 22;
constexpr int16_t kLugRadius = 6;
constexpr int16_t kLugMargin = 33;
constexpr int16_t kLugBorder = 2;

constexpr int16_t kHeaderH = 40;
constexpr int16_t kButtonsW = 40;  // zonas tactiles de "<" y ">"
constexpr int16_t kBottomH = 10;
constexpr int16_t kDaysNameH = 10;

// Origen vertical del cuerpo (bajo las orejas y la cabecera).
constexpr int16_t kHeaderY = kY + kLugH / 2;
constexpr int16_t kBodyY = kHeaderY + kHeaderH;
constexpr int16_t kBodyH = kH - kHeaderH - kBottomH - kLugH / 2;

constexpr int16_t kCellW = (kW - 1) / 7;
constexpr int16_t kCellH = (kBodyH + 1 - kDaysNameH) / 6;
constexpr int16_t kGridY = kBodyY + kDaysNameH + 1;

constexpr int16_t kRows = 6;
constexpr int16_t kCols = 7;
constexpr int16_t kCells = kRows * kCols;  // 42

constexpr int16_t kTodayRingWidth = 4;
constexpr int16_t kHolidayLineH = 4;
constexpr int16_t kHolidayLinePad = 3;

constexpr int16_t kLegendX = 80;
constexpr int16_t kLegendY = 285;
constexpr int16_t kLegendMargin = 5;
constexpr int16_t kLegendRectW = 20;
constexpr int16_t kLegendRectH = 8;
constexpr int16_t kLegendH = 14;
}  // namespace cal

// ---- Reloj ----------------------------------------------------------------
namespace clock {
constexpr int16_t kX = 283;
constexpr int16_t kY = 17;
constexpr int16_t kSecondsLeftMargin = 2;

// Alto de la region de HH:MM. NO se deriva de fontHeight(): el .vlw de
// roboto-condensed-48 lleva un descent negativo en su cabecera, asi que
// TFT_eSPI calcula yAdvance = 39 cuando los digitos miden ~48 px de alto. Con
// fontHeight()+6 el texto salia recortado 3 px por abajo.
constexpr int16_t kHmH = 54;
constexpr int16_t kH = kHmH;

// Alto REAL de los digitos de roboto-condensed-48, que no es kHmH: esa incluye
// holgura. El AM/PM se alinea contra esto, no contra el fondo de la region, o
// queda un par de pixeles por debajo de la hora.
constexpr int16_t kGlyphH = 48;
}  // namespace clock

// ---- Dia de la semana -----------------------------------------------------
namespace day {
constexpr int16_t kCenterX = 380;
constexpr int16_t kY = 76;
constexpr int16_t kH = 34;
}  // namespace day

// ---- Clima ----------------------------------------------------------------
namespace climate {
constexpr int16_t kX = 286;
constexpr int16_t kY = 120;
constexpr int16_t kH = 56;
constexpr int16_t kMargin = 8;
constexpr int16_t kIconW = 24;
constexpr int16_t kIconH = 24;
constexpr int16_t kIconLeftMargin = 2;
constexpr int16_t kLineW = 2;
}  // namespace climate

// ---- Botones de escena ----------------------------------------------------
namespace scenes {
constexpr int16_t kCount = 4;
constexpr int16_t kLineX = 285;
constexpr int16_t kLineY = 190;
constexpr int16_t kX = 282;
constexpr int16_t kY = 196;
constexpr int16_t kTotalW = 194;
constexpr int16_t kHMargin = 8;
constexpr int16_t kVMargin = 4;
constexpr int16_t kButtonH = 50;
constexpr int16_t kButtonW = (kTotalW - kHMargin) / 2;
constexpr int16_t kRadius = 10;
constexpr int16_t kBorder = 3;
constexpr int16_t kInnerRadius = kRadius - kBorder;

// Texto de los dos estados especiales de una escena con "timer". Son LINEAS
// BASE, y se dibujan con C_BASELINE, no con el CC_DATUM + baselineFix del resto
// de la interfaz. Apilar dos lineas de fuentes distintas con el datum centrado
// NO sale: TFT_eSPI centra contra fontHeight(), que es maxAscent + maxDescent de
// cada .vlw, y esa relacion cambia de una a otra -- las dos lineas acaban
// solapandose. Con C_BASELINE la y que se pasa es la y que sale, y las cuentas
// se pueden hacer sobre el papel contra las metricas reales de cada fuente:
//
//   roboto-16  mayusculas 15 px sobre la base, rabos 4 por debajo
//   rubik-20   digitos    18 px sobre la base, sin rabos
//   rubik-8    mayusculas  8 px sobre la base, rabos 3 por debajo
//
// El interior util del boton va de y = 3 a y = 47 (50 de alto menos el borde).

// EN REPOSO, con temporizador: el rotulo sube y debajo aparece un reloj diminuto
// con la duracion. Es lo unico que distingue este boton de uno inmediato ANTES
// de pulsarlo, que es justo cuando hace falta saberlo.
//   rotulo roboto-16 -> tinta 10..29 (mayusculas hasta 25, rabos de g y p hasta 29)
//   reloj + duracion -> tinta 30..41
//
// Es lo mas junto que pueden ir. Ajustado a ojo sobre la placa con la etiqueta
// Cama, que no tiene rabos: ahi el hueco aparente son 5 px. Una etiqueta que si
// los tenga (Apagar) deja un solo pixel de aire sobre el aro del reloj, asi que
// de aqui no se puede bajar mas sin subir tambien el rotulo.
constexpr int16_t kHintLabelBaseline = 25;
constexpr int16_t kHintBaseline = 39;
constexpr int16_t kClockR = 5;    // radio del reloj; 11 px de diametro
constexpr int16_t kClockGap = 3;  // hueco entre el reloj y la duracion

// CONTANDO: el rotulo se encoge a una linea propia arriba y el M:SS ocupa la de
// abajo, encima de la barra.
//   rotulo rubik-8  -> tinta 8..19
//   M:SS   rubik-20 -> tinta 25..43
constexpr int16_t kCountLabelBaseline = 16;
constexpr int16_t kCountTimeBaseline = 43;

// Por debajo de este ancho la barra ya no se dibuja: fillSmoothRoundRect con un
// radio mayor que la mitad del ancho no degrada, dibuja basura.
constexpr int16_t kBarMinW = 4;

// La franja de estado arranca en y = 302 (ui/StatusOverlay.cpp) y el bloque de
// escenas acaba justo encima. Se comprueba aqui porque kButtonH ya crecio una vez
// para meter el aviso de temporizador, y la siguiente pasaria desapercibida.
static_assert(kY + 2 * kButtonH + kVMargin <= 300,
              "los botones de escena pisan la franja de estado");
}  // namespace scenes

// ---- Boton de tema --------------------------------------------------------
namespace themeBtn {
constexpr int16_t kX = 6;
constexpr int16_t kY = 284;
constexpr int16_t kW = 31;
constexpr int16_t kH = 31;
constexpr int16_t kRadius = 5;
constexpr int16_t kBorder = 1;
constexpr int16_t kIconW = 24;
constexpr int16_t kIconH = 24;
}  // namespace themeBtn

// ---- Mensajes emergentes --------------------------------------------------
namespace popup {
constexpr int16_t kW = 350;
constexpr int16_t kH = 120;
constexpr int16_t kRadius = 20;
constexpr int16_t kLineW = 3;
constexpr int16_t kX = (kScreenW - kW) / 2;
constexpr int16_t kY = (kScreenH - kH) / 2;
}  // namespace popup

// ---- Pantalla Stream Deck -------------------------------------------------
// Rejilla de 5x3 teclas cuadradas, como un Stream Deck MK.2, y una franja abajo
// con la pagina. Una tecla de 86 px cabe entera en el sprite compartido
// (Canvas::kPreferredH = 96), asi que se pinta de una sola pasada.
namespace deck {
constexpr int16_t kCols = 5;
constexpr int16_t kRows = 3;
constexpr int16_t kCount = kCols * kRows;
constexpr int16_t kKey = 86;
constexpr int16_t kGap = 8;
constexpr int16_t kRadius = 12;
constexpr int16_t kGridW = kCols * kKey + (kCols - 1) * kGap;  // 462
constexpr int16_t kX0 = (kScreenW - kGridW) / 2;                // 9
constexpr int16_t kY0 = 8;
constexpr int16_t kGridBottom = kY0 + kRows * kKey + (kRows - 1) * kGap;  // 282
// Iconos de 80x80 en RGB565: dejan 3 px de marco dentro de la tecla.
constexpr int16_t kIcon = 80;

// Franja de pagina, partida en dos regiones porque el sprite no llega a 480.
constexpr int16_t kBarY = kGridBottom + 4;
constexpr int16_t kBarH = kScreenH - kBarY;  // 34
constexpr int16_t kBarHalfW = kScreenW / 2;

constexpr int16_t keyX(int16_t i) { return kX0 + (i % kCols) * (kKey + kGap); }
constexpr int16_t keyY(int16_t i) { return kY0 + (i / kCols) * (kKey + kGap); }

static_assert(kGridW <= kScreenW, "la rejilla del deck no cabe a lo ancho");
static_assert(kBarH >= 24, "la franja de pagina del deck se queda sin sitio");
}  // namespace deck

}  // namespace layout
