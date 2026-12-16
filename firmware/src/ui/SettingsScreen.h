// Pantalla de Ajustes: brillo y volumen con dos deslizadores.
//
// Se abre manteniendo el boton fisico (ver ModeManager::toggleSettings) y se
// cierra con el boton, con la flecha de arriba o manteniendolo otra vez.
//
// BRILLO, con dos modos (selector AUTO | MANUAL):
//   - AUTO: no se fija un brillo, se ajusta la SENSIBILIDAD del sensor de luz
//     (LightSensor::setGain). Dentro de la carcasa le llega menos luz y el
//     automatico cree que es mas de noche. La marca de la pista es x1.
//   - MANUAL: el deslizador es el brillo y el sensor no lo toca. Hace falta si
//     la luz del puesto no llega al sensor (medido: dentro de la carcasa leia
//     lo mismo que tapado, y ninguna ganancia saca senal del ruido).
// Cada modo recuerda su valor.
//
// El brillo lo lleva main.cpp (es quien tiene el sensor); esta pantalla lo
// pide y lo cambia por los ganchos de Hooks. El volumen es del altavoz de la
// placa y lo lleva ella misma con hw/Audio y core/Settings.
//
// Los encoders, con Ajustes a la vista: el 1 mueve el brillo y el 2 el volumen.
#pragma once

#include <Arduino.h>

#include "core/Canvas.h"

class SettingsScreen {
 public:
  struct Hooks {
    uint8_t (*brightness)();                  // brillo que se ve ahora, %
    int8_t (*lightGain)();                    // compensacion del sensor guardada
    void (*setLightGain)(int8_t steps, bool save);  // save = al soltar
    bool (*manual)();                         // brillo en modo manual
    void (*setManual)(bool manual);           // cambia de modo (y guarda)
    uint8_t (*manualPct)();                   // brillo del modo manual, %
    void (*setManualPct)(uint8_t pct, bool save);
    void (*close)();                          // volver a la pantalla anterior
  };

  static constexpr uint8_t kManualFloor = 5;  // por debajo el panel parece apagado

  void begin(const Hooks& hooks);

  void redrawAll(Canvas& c);
  void tick(Canvas& c);

  void onTouchDown(int16_t x, int16_t y);
  void onTouchMove(int16_t x, int16_t y);
  void onTouchUp();
  void onEncoder(uint8_t encoder, int8_t steps, bool pressed);

  // Guarda en NVS lo que hayan movido los encoders y aun no se haya guardado.
  // Llamarlo al salir de la pantalla.
  void flush();

 private:
  enum : uint8_t {
    kDirtyHeader = 1,
    kDirtyBrightness = 2,
    kDirtyVolume = 4,
    kDirtyFooter = 8,
    kDirtyAll = 0xFF,
  };
  enum class Drag : uint8_t { None, Brightness, Volume, Back, ModeAuto, ModeManual };

  void _renderHeader(Canvas& c);
  void _renderBrightness(Canvas& c);
  void _renderVolume(Canvas& c);
  void _renderFooter(Canvas& c);
  // f: posicion del deslizador, 0..1. mark: marca fija en la pista (<0 = sin).
  // mode: selector AUTO|MANUAL a la derecha (-1 = sin selector, 0 = AUTO
  // marcado, 1 = MANUAL); con selector, el valor va junto al rotulo.
  void _renderSliderRow(Canvas& c, int16_t top, const char* label, const char* value, float f,
                        float mark, int8_t mode, const char* note);

  void _setVolume(uint8_t v, bool save);
  void _dragTo(int16_t x, bool save);

  Hooks _hooks{};
  uint8_t _dirty = kDirtyAll;
  Drag _drag = Drag::None;
  uint8_t _shownBrightness = 255;
  int8_t _shownGain = 127;
  int8_t _shownManual = -1;
};
