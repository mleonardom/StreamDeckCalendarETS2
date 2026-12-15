// Boton de escena domotica.
//
// Aqui vive el feedback de presion: en el firmware anterior pulsar uno de estos
// no producia ningun cambio visual, asi que no habia forma de saber si el toque
// habia registrado. Ahora el ciclo es
//
//     Idle -> Pressed (al bajar el dedo, repintado inmediato)
//          -> Sending (publicado, esperando resultado)
//          -> Ack / Error (destello breve) -> Idle
//
// Las escenas que traen "timer" meten un desvio antes de publicar:
//
//     Idle -> Pressed -> Counting (el interior se vuelve barra de progreso)
//          -> Sending al llegar a cero -> Ack / Error
//
// Y se anuncian EN REPOSO con un reloj diminuto y su duracion bajo el rotulo.
// Sin eso, dos botones identicos hacen cosas distintas al tocarlos y no hay
// forma de saber cual antes de pulsar.
//
// Quien decide el desvio NO es el boton ni el tactil, sino la accion de
// main.cpp: es la unica que sabe si ya habia una cuenta atras corriendo. El
// boton solo dibuja el estado en el que lo dejen.
#pragma once

#include "ui/Widget.h"

class SceneButton : public Widget {
 public:
  void init(uint8_t index);

  void render(Canvas& c) override;
  void renderPressState(Canvas& c) override { render(c); }

  // Marca sucio cuando avanza la cuenta atras: al cambiar el segundo que se
  // muestra, o al ganar o perder la barra un pixel. Sin esto el boton se
  // quedaria congelado en el instante en que se armo, porque nada mas lo toca.
  //
  // Se llama SIEMPRE, este contando o no: es tambien lo que rearma el estado
  // interno al salir de Counting.
  void tickCountdown(uint32_t now);

  uint8_t index() const { return _index; }
  const char* value() const;
  bool hasScene() const;

 private:
  // Reloj + duracion bajo el rotulo, en reposo.
  void _renderTimerHint(Canvas& c, TFT_eSprite& r, uint16_t secs, uint16_t color, uint16_t fill,
                        int16_t offset);
  // Barra de progreso, rotulo pequeno y M:SS, mientras cuenta.
  void _renderCountdown(Canvas& c, TFT_eSprite& r, uint16_t border);

  uint8_t _index = 0;

  // Lo ultimo que se pinto de la cuenta atras. -1 = no se esta contando, que es
  // lo que hace que el primer tick tras armar siempre repinte.
  int16_t _barW = -1;
  uint16_t _shownSecs = 0;
};
