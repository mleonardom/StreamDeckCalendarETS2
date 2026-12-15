// Panel y retroiluminacion.
#pragma once

#include <Arduino.h>
#include <TFT_eSPI.h>

namespace display {

// El panel es 320x480 nativo; se usa apaisado, 480x320.
//
// Rotacion 1 y no 3: en la ES3C40P, con la 3 el USB-C queda a la IZQUIERDA y el
// cable estorba en el escritorio. La 1 es la misma imagen girada 180 grados,
// con el USB a la DERECHA. El tactil (hw/TouchInput.cpp) deriva su
// transformacion de esta constante.
constexpr uint8_t kRotation = 1;
constexpr int16_t kWidth = 480;
constexpr int16_t kHeight = 320;

extern TFT_eSPI tft;

void begin();

// Curva de gamma del panel (ver kGammas en Display.cpp). Se aplica al
// instante, sin repintar.
uint8_t gammaCount();
uint8_t gamma();
const char* gammaName(uint8_t i);
void setGamma(uint8_t i);

}  // namespace display

// Retroiluminacion por PWM (LEDC) en vez del digitalWrite del proyecto
// anterior. El fade es no bloqueante: fadeTo() fija un objetivo y tick() lo
// persigue desde la tarea de UI.
class Backlight {
 public:
  static void begin(uint8_t startPercent = 0);

  // Salta al valor sin transicion.
  static void set(uint8_t percent);

  // Fija el objetivo; tick() se encarga de la rampa.
  static void fadeTo(uint8_t percent, uint16_t durationMs = 250);

  // Llamar desde el bucle de UI. Devuelve true si sigue en transicion.
  static bool tick();

  static uint8_t current() { return _current; }
  static uint8_t target() { return _target; }
  static bool isOn() { return _target > 0; }

 private:
  static void _apply(uint8_t percent);

  static uint8_t _current;
  static uint8_t _target;
  static uint8_t _rampStart;
  static uint32_t _rampStartMs;
  static uint16_t _rampMs;
};
