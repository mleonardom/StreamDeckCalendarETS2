// TEMT6000: fototransistor con su resistencia de carga de 10k en el modulo, asi
// que la salida es una TENSION proporcional a la luz. Aproximado: ~5 mV por lux,
// saturando a 3,3 V hacia los 650 lux.
//
// Sustituye al LDR digital del FNK0103-S, que solo decia claro/oscuro. Aqui hay
// dos salidas:
//
//   - level(): 0..1 en escala LOGARITMICA. El ojo percibe la luz en logaritmo:
//     con una escala lineal, todo lo que pasa entre una lampara de mesa y la
//     penumbra quedaria comprimido en el 5% de abajo del rango.
//   - isDark(): para el tema automatico, con histeresis doble (dos umbrales y
//     un tiempo de permanencia), porque cada cambio de tema repinta la
//     pantalla entera.
//
// La lectura se suaviza con una media exponencial de ~2 s: una mano que pasa
// por delante del sensor no debe mover el brillo.
#pragma once

#include <Arduino.h>

class LightSensor {
 public:
  void begin(uint8_t pin);

  // Llamar cada ~100 ms. Devuelve true si cambio isDark() o si level() se movio
  // lo bastante como para reajustar el brillo.
  bool update();

  float level() const { return _level; }
  bool isDark() const { return _dark; }

  // Ultima tension suavizada, en mV, tal como la da el modulo. Diagnostico.
  float millivolts() const { return _mv; }
  // La misma, compensada con la ganancia: la que usan el brillo y el tema.
  float effectiveMillivolts() const { return _eff(_mv); }

  // Compensacion de la carcasa (Ajustes): dentro de la caja al sensor le llega
  // menos luz, y sin esto el brillo y el tema creen que es mas de noche de lo
  // que es. `steps` en cuartos de octava: 0 = x1, +4 = x2, +8 = x4, -4 = x0,5.
  // Se multiplica la luz POR ENCIMA del suelo del ADC (kDarkMv): tapado del
  // todo sigue siendo oscuro.
  // reseedTheme: fijar el tema ya, sin la espera de permanencia (al arrancar).
  void setGain(int8_t steps, bool reseedTheme);
  static constexpr int8_t kGainMin = -8;   // x0,25
  static constexpr int8_t kGainMax = 16;   // x16
  static float gainOf(int8_t steps);

 private:
  // Extremos de la escala logaritmica, en mV a la salida del modulo. Por
  // debajo de kDarkMv el panel ya va al minimo; por encima de kBrightMv, al
  // maximo. POR CALIBRAR en la mesa real con la orden 'l' de serie.
  //
  // MEDIDO en la placa: el sensor tapado del todo no baja de ~50 mV (suelo del
  // ADC del S3 a 11 dB, que nunca da 0). Con luz de habitacion tenue, ~88 mV;
  // con la lampara encendida, ~330 mV.
  static constexpr float kDarkMv = 50.0f;
  static constexpr float kBrightMv = 1500.0f;

  // Tema: pasa a oscuro por debajo de kDarkEnterMv y vuelve a claro por encima
  // de kDarkExitMv. El hueco entre los dos es la histeresis. Los umbrales
  // antiguos (40/90) estaban por debajo del suelo: el tema nunca cambiaba. Con
  // 60/80 cambiaba, pero tan tarde que el brillo ya estaba al minimo. Ahora
  // la penumbra (~88 mV) ya es oscuro y la lampara (~330 mV), claro.
  static constexpr float kDarkEnterMv = 130.0f;
  static constexpr float kDarkExitMv = 180.0f;
  static constexpr uint32_t kStableMs = 4000;

  // Media exponencial a 10 Hz: alfa 0,05 => constante de tiempo de ~2 s.
  static constexpr float kAlpha = 0.05f;

  // Cambio minimo de level() que se considera digno de reajustar el brillo.
  static constexpr float kLevelStep = 0.02f;

  float _computeLevel(float mv) const;
  float _eff(float mv) const { return mv <= kDarkMv ? mv : kDarkMv + (mv - kDarkMv) * _gain; }

  float _gain = 1.0f;
  uint8_t _pin = 0;
  float _mv = 0.0f;
  float _level = 1.0f;
  float _reportedLevel = 1.0f;
  bool _dark = false;
  bool _candidate = false;
  uint32_t _candidateSince = 0;
};
