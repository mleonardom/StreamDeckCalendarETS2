#include "hw/LightSensor.h"

#include <math.h>

void LightSensor::begin(uint8_t pin) {
  _pin = pin;
  // 11 dB: rango de ~0 a 3,1 V, el mas amplio. analogReadMilliVolts() aplica la
  // calibracion de fabrica del ADC, que en el S3 corrige bastante la curva.
  analogSetPinAttenuation(_pin, ADC_11db);

  // Se siembra con una media de varias lecturas para no arrancar con el brillo
  // al maximo y bajarlo dos segundos despues.
  uint32_t acc = 0;
  for (uint8_t i = 0; i < 16; ++i) acc += analogReadMilliVolts(_pin);
  _mv = float(acc) / 16.0f;

  _level = _computeLevel(_mv);
  _reportedLevel = _level;
  _dark = _mv < kDarkEnterMv;
  _candidate = _dark;
  _candidateSince = millis();
  Serial.printf("[luz] %.0f mV al arrancar -> nivel %.2f, %s\n", _mv, _level,
                _dark ? "oscuro" : "claro");
}

float LightSensor::_computeLevel(float mv) const {
  if (mv <= kDarkMv) return 0.0f;
  if (mv >= kBrightMv) return 1.0f;
  return logf(mv / kDarkMv) / logf(kBrightMv / kDarkMv);
}

float LightSensor::gainOf(int8_t steps) { return powf(2.0f, float(steps) / 4.0f); }

void LightSensor::setGain(int8_t steps, bool reseedTheme) {
  if (steps < kGainMin) steps = kGainMin;
  if (steps > kGainMax) steps = kGainMax;
  _gain = gainOf(steps);
  _level = _computeLevel(_eff(_mv));
  // _reportedLevel no se toca: el siguiente update() ve el salto y reajusta.
  if (reseedTheme) {
    _dark = _eff(_mv) < kDarkEnterMv;
    _candidate = _dark;
    _candidateSince = millis();
    _reportedLevel = _level;
  }
}

bool LightSensor::update() {
  _mv += kAlpha * (float(analogReadMilliVolts(_pin)) - _mv);
  const float mv = _eff(_mv);
  _level = _computeLevel(mv);

  bool changed = false;

  // Tema: el candidato solo cambia al cruzar el umbral del lado contrario.
  bool want = _candidate;
  if (_candidate && mv > kDarkExitMv) want = false;
  if (!_candidate && mv < kDarkEnterMv) want = true;
  if (want != _candidate) {
    _candidate = want;
    _candidateSince = millis();
  }
  if (_candidate != _dark && millis() - _candidateSince >= kStableMs) {
    _dark = _candidate;
    changed = true;
  }

  if (fabsf(_level - _reportedLevel) >= kLevelStep) {
    _reportedLevel = _level;
    changed = true;
  }
  return changed;
}
