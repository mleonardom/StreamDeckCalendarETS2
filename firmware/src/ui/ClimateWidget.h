// Temperatura y humedad con sus iconos, separadas por una linea vertical.
#pragma once

#include "ui/Widget.h"

class ClimateWidget : public Widget {
 public:
  ClimateWidget();
  void render(Canvas& c) override;

  // Solo marca sucio si el cambio es perceptible. El firmware anterior
  // comparaba contra unos campos que nunca se asignaban, asi que repintaba cada
  // 30 s pasara lo que pasara.
  bool setReadings(float temperature, float humidity);
  void setValid(bool valid);

 private:
  float _temperature = 0.0f;
  float _humidity = 0.0f;
  bool _valid = false;
};
