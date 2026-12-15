// Boton fisico de cambio de pantalla (GPIO14, pulsador a GND, pull-up interno).
//
// Heredado de MultyDeskETS2, donde la tecla iba en el GPIO35 de la Freenove: sin
// pull interno, con la entrada flotando y, durante semanas, cableada a 5 V por
// error. Aquello genero rafagas de pulsaciones fantasma, y de ahi vienen las
// dos defensas que se conservan aunque con el pull-up interno ya no deberian
// hacer falta:
//
//   1. El nivel de reposo se APRENDE al arrancar (muestreo por mayoria), en vez
//      de darlo por sabido. Asi da igual la polaridad del circuito.
//   2. Solo cuenta como pulsacion una desviacion de ese reposo SOSTENIDA
//      kPressMs. Hace ademas de antirrebote mecanico.
//
// Ojo con la defensa 1: si el boton esta PULSADO al arrancar (para forzar el
// portal), el reposo aprendido saldria invertido. begin() lo resuelve: con
// pull-up el reposo es ALTO por construccion, y solo se aprende si el pin no
// tiene pull.
#pragma once

#include <Arduino.h>

class KeyButton {
 public:
  enum class Event : uint8_t { None, ShortPress, LongPress };

  // pullUp: el pin tiene pull-up (interno o externo) y reposa en ALTO.
  void begin(uint8_t pin, bool pullUp = true);

  // Llamar desde el bucle de interfaz. No bloquea.
  Event update();

  // Nivel ya estabilizado, no la lectura cruda.
  bool isPressed() const { return _pressed; }

  // Nivel de reposo aprendido al arrancar.
  bool idleLevel() const { return _idle; }

  // Lectura cruda del pin. Solo para diagnostico.
  bool rawLevel() const;

 private:
  // 80 ms: por encima de cualquier rafaga de ruido observada y por debajo de lo
  // que se percibe como retardo al pulsar.
  static constexpr uint32_t kPressMs = 80;
  static constexpr uint32_t kShortMaxMs = 1500;
  static constexpr uint32_t kLongMs = 2000;

  // 250 muestras a 1 ms. La ventana tiene que ser MUCHO mas larga que los
  // pulsos de ruido (~2 ms medidos) para que la mayoria refleje el ciclo de
  // trabajo real: con una ventana de 13 ms era facil caer dentro de una rafaga
  // y aprender el reposo invertido, que deja el boton pulsado para siempre.
  static constexpr uint16_t kIdleSamples = 250;

  uint8_t _pin = 0;
  bool _idle = false;      // nivel de reposo aprendido
  bool _raw = false;       // ultima lectura cruda
  bool _pressed = false;   // estado aceptado
  bool _longFired = false;
  uint32_t _changedAt = 0;
  uint32_t _pressedAt = 0;
};
