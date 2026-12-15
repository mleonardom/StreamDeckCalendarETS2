#include "ui/ThemeButton.h"

#include "Layout.h"
#include "core/Theme.h"

namespace lt = layout::themeBtn;

ThemeButton::ThemeButton() {
  setId(WidgetId::ThemeButton);
  setBounds(lt::kX, lt::kY, lt::kW, lt::kH);
  // El boton mide 31 px y esta pegado a la esquina inferior izquierda. En la
  // placa, 4 de cada 6 toques llegaron con y=316..319, por debajo del borde
  // (315): el dedo cae medio fuera. Con 10 px de margen la zona va hasta el
  // canto de la pantalla.
  setHitPad(10);
}

void ThemeButton::render(Canvas& c) {
  const Theme& t = theme::active();

  // Al pulsar se invierten borde y fondo: cambio evidente sin mover nada.
  const bool pressed = (_press == PressState::Pressed);
  const uint16_t border = pressed ? t.themeButtonBackground : t.themeButtonBorder;
  const uint16_t fill = pressed ? t.themeButtonBorder : t.themeButtonBackground;

  TFT_eSprite& r = c.open(_bounds.x, _bounds.y, _bounds.w, _bounds.h, t.background);

  r.fillSmoothRoundRect(0, 0, _bounds.w, _bounds.h, lt::kRadius, border, t.background);
  r.fillSmoothRoundRect(lt::kBorder, lt::kBorder, _bounds.w - lt::kBorder * 2,
                        _bounds.h - lt::kBorder * 2, lt::kRadius - lt::kBorder, fill,
                        border);

  const uint16_t* icon;
  if (theme::isAutomatic()) {
    icon = t.iconRoutine;
  } else if (theme::activeId() == ThemeId::Dark) {
    icon = t.iconDarkMode;
  } else {
    icon = t.iconLightMode;
  }

  r.setSwapBytes(true);
  r.pushImage((_bounds.w - lt::kIconW) / 2, (_bounds.h - lt::kIconH) / 2, lt::kIconW,
              lt::kIconH, icon);

  c.commit();
}
