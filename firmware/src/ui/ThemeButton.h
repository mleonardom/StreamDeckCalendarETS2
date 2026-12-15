// Boton que cicla Auto -> Claro -> Oscuro. Muestra el icono del modo activo.
#pragma once

#include "ui/Widget.h"

class ThemeButton : public Widget {
 public:
  ThemeButton();
  void render(Canvas& c) override;
  void renderPressState(Canvas& c) override { render(c); }
};
