// Franja de estado en la esquina inferior derecha.
//
// Sustituye a los popups bloqueantes del firmware anterior, que paraban el
// dispositivo con delay(2000) en el splash y, si fallaba el WiFi, con
// screenErrorMessageAndWait("ERROR de WiFi", 200000): 200 segundos muerto.
// Aqui la pantalla principal esta viva desde el primer momento y el estado se
// cuenta en una linea que no tapa nada.
#pragma once

#include "ui/Widget.h"

enum class StatusLevel : uint8_t { Info, Warning, Error, Ok };

class StatusOverlay : public Widget {
 public:
  StatusOverlay();
  void render(Canvas& c) override;

  // Fija el mensaje. Pasar nullptr o "" lo oculta. autoHideMs = 0 lo deja fijo.
  void set(const char* text, StatusLevel level = StatusLevel::Info,
           uint32_t autoHideMs = 0);
  void clear();

  void tick();
  bool visible() const { return _text[0] != '\0'; }

 private:
  char _text[40] = {};
  StatusLevel _level = StatusLevel::Info;
  uint32_t _hideAt = 0;
};
