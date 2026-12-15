// Nombre del dia de la semana, centrado bajo el reloj.
#pragma once

#include "ui/Widget.h"

class DayWidget : public Widget {
 public:
  DayWidget();
  void render(Canvas& c) override;
  void setTimeValid(bool valid);

 private:
  bool _valid = false;
  bool _metrics = false;
  int16_t _w = 0;
};
