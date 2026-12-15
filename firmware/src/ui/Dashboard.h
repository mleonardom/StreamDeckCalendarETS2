// Router del tablero: decide que pagina se ve, que hay que repintar y con que
// valores. Las paginas solo dibujan; todas las politicas (degradacion por falta
// de datos, parpadeos, histeresis del exceso, suavizado) viven aqui.
#pragma once

#include <Arduino.h>

#include "core/Canvas.h"
#include "model/Ets2State.h"
#include "ui/DashView.h"

class Dashboard {
 public:
  void begin(Canvas& c, uint8_t page);

  // Llamar desde el bucle de interfaz. `state` es el ultimo estado conocido.
  void tick(Canvas& c, const Ets2State& state, LinkState link, uint32_t now);

  // Un nuevo estado acaba de llegar del buzon de la tarea de red.
  void onNewState(const Ets2State& state);

  void onTouchDown(int16_t x, int16_t y);
  void nextPage();
  void prevPage();

  // Repintado completo. Lo llama el gestor de modos al devolverle la pantalla,
  // porque mientras mandaba el escritorio no se repinto nada de aqui.
  void forceRedraw() { redrawAll(); }

  uint8_t page() const { return _page; }

 private:
  void setPage(uint8_t page);
  void redrawAll();

  uint8_t _page = 0;
  bool _pageChanged = true;
  uint32_t _dirty = zone::kAll;

  Ets2State _prev;      // ultimo estado ya pintado
  DashView _view;

  bool _blinkOn = false;
  bool _blinkersWere = false;  // para reiniciar la fase al accionar la palanca
  bool _alertOn = false;
  uint32_t _blinkAt = 0;
  uint32_t _alertAt = 0;

  bool _stale = false;
  bool _dead = false;
  uint8_t _overLevel = 0;
  uint32_t _overSince = 0;
  uint32_t _underSince = 0;

  uint16_t _speedShown = 0;
  uint16_t _rpmShown = 0;
  int16_t _arcFilled = -1;
};
