// Calendario del mes: cabecera con mes/ano y botones < >, rejilla de 6x7,
// circulo del dia actual, subrayado de festivos y leyenda.
//
// Se dibuja por bandas horizontales, cada una con un solo blit:
//
//   banda superior : orejas + cabecera + botones + fila de nombres de dia
//   6 filas semana : una por semana, repintables por separado
//   banda inferior : borde redondeado de abajo
//   leyenda        : etiquetas y colores de los paises con festivos
//
// Eso permite que llegar un pais de festivos por MQTT repinte solo las filas
// afectadas, en vez de los 232 ms de calendario completo que costaba antes
// (y que el firmware anterior pagaba TRES veces, una por pais).
#pragma once

#include "ui/Widget.h"

class CalendarWidget : public Widget {
 public:
  CalendarWidget();

  void render(Canvas& c) override;

  // Zonas tactiles de "<" y ">" (no son Widgets propios porque viven dentro de
  // la banda de cabecera).
  const Rect& prevBounds() const { return _prevBounds; }
  const Rect& nextBounds() const { return _nextBounds; }

  void setPrevPress(PressState s);
  void setNextPress(PressState s);
  PressState prevPress() const { return _prevPress; }
  PressState nextPress() const { return _nextPress; }
  void tickButtons();

  // Navegacion. Reconstruye el modelo y marca todo sucio.
  void showMonth(uint16_t year, uint8_t month);
  void nextMonth();
  void prevMonth();
  void goToToday();

  uint16_t shownYear() const;
  uint8_t shownMonth() const;

  // Marca sucias solo las filas indicadas por la mascara de bits (bit n = fila
  // n). Lo usa la llegada de festivos.
  void markRowsDirty(uint8_t rowMask);
  void markLegendDirty();
  void markHeaderDirty();

 private:
  void _renderHeaderBand(Canvas& c);
  void _renderWeekRow(Canvas& c, uint8_t row);
  void _renderBottomBand(Canvas& c);
  void _renderLegend(Canvas& c);
  void _drawDayCell(TFT_eSprite& r, Canvas& c, uint8_t index, int16_t cellX);
  uint16_t _dayColor(uint8_t flags) const;

  Rect _prevBounds;
  Rect _nextBounds;
  PressState _prevPress = PressState::Idle;
  PressState _nextPress = PressState::Idle;
  uint32_t _prevFlashUntil = 0;
  uint32_t _nextFlashUntil = 0;

  uint8_t _dirtyRows = 0x3F;  // las 6 filas
  bool _dirtyHeader = true;
  bool _dirtyBottom = true;
  bool _dirtyLegend = true;
};
