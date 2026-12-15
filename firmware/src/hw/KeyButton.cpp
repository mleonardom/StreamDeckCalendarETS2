#include "hw/KeyButton.h"

void KeyButton::begin(uint8_t pin, bool pullUp) {
  _pin = pin;

  if (pullUp) {
    // Con pull-up el reposo es ALTO por construccion. No se aprende: el boton
    // puede estar pulsado justo ahora (mantenerlo al arrancar abre el portal),
    // y aprender en ese momento dejaria el reposo invertido.
    pinMode(_pin, INPUT_PULLUP);
    delayMicroseconds(50);
    _idle = true;
    Serial.printf("[boton] GPIO%u con pull-up, reposo ALTO (ahora %s)\n", _pin,
                  rawLevel() ? "suelto" : "PULSADO");
  } else {
    // Pin sin pull: se aprende el reposo por mayoria, como en MultyDeskETS2.
    pinMode(_pin, INPUT);
    uint16_t highs = 0;
    for (uint16_t i = 0; i < kIdleSamples; ++i) {
      if (rawLevel()) ++highs;
      delayMicroseconds(1000);
    }
    _idle = highs > kIdleSamples / 2;
    Serial.printf("[boton] reposo aprendido: %s (%u/%u muestras en ALTO)\n",
                  _idle ? "ALTO" : "BAJO", highs, kIdleSamples);
  }

  // Si ya esta pulsado se acepta como tal, sin generar un evento: soltarlo
  // tras abrir el portal no debe contar como pulsacion corta.
  _raw = rawLevel();
  _pressed = (_raw != _idle);
  _longFired = _pressed;
  _changedAt = millis();
  _pressedAt = _changedAt;
}

bool KeyButton::rawLevel() const { return digitalRead(_pin) == HIGH; }

KeyButton::Event KeyButton::update() {
  const uint32_t now = millis();
  const bool raw = rawLevel();

  // Cualquier cambio de la lectura cruda reinicia la cuenta. Un nivel que no se
  // sostiene kPressMs no llega a existir para el resto del programa.
  if (raw != _raw) {
    _raw = raw;
    _changedAt = now;
    return Event::None;
  }
  if (now - _changedAt < kPressMs) return Event::None;

  // Pulsada = desviacion sostenida del reposo, sea cual sea la polaridad.
  const bool wantPressed = (raw != _idle);
  Event result = Event::None;

  if (wantPressed != _pressed) {
    _pressed = wantPressed;
    if (wantPressed) {
      _pressedAt = now;
      _longFired = false;
    } else if (!_longFired && (now - _pressedAt) < kShortMaxMs) {
      result = Event::ShortPress;
    } else {
      _longFired = false;
    }
  } else if (wantPressed && !_longFired && (now - _pressedAt) >= kLongMs) {
    // La pulsacion larga se avisa al cumplirse el tiempo, sin esperar a soltar.
    _longFired = true;
    result = Event::LongPress;
  }

  return result;
}
