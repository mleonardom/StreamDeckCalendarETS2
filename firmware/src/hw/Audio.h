// Altavoz de la ES3C40P: codec ES8311 (I2C 0x18) + amplificador FM8002E.
//
// Los sonidos se SINTETIZAN al vuelo (tonos con envolvente), sin archivos ni
// PCM en flash: son avisos cortos y asi el volumen y el timbre se ajustan
// cambiando un numero.
//
// Una tarea propia escribe en el I2S; play() solo encola y vuelve al
// instante, asi que se puede llamar desde la UI sin frenar el pintado.
//
// El amplificador solo se enciende mientras suena algo (y un rato despues):
// encendido en silencio deja un soplido de fondo en el altavoz.
#pragma once

#include <Arduino.h>

namespace audio {

enum class Sound : uint8_t {
  Click,   // tecla de la Deck
  Page,    // cambio de pantalla con el boton fisico
  Alert,   // vencimiento del temporizador de una escena
  Error,   // accion que no se pudo hacer (p. ej. tecla de la app sin la app)
  Test,    // escala de prueba (orden 'a' por serie)
};

// Inicializa el codec y el I2S y arranca la tarea. Necesita el bus I2C ya
// iniciado. Devuelve false si el ES8311 no responde (el resto sigue igual,
// solo que mudo).
bool begin(uint8_t volumePercent);

void play(Sound s);

// 0..100. 0 = silencio. Se aplica en el codec, al instante.
void setVolume(uint8_t percent);
uint8_t volume();

// Diagnostico: estado, registros del ES8311 y pin del amplificador.
void dump();
// Diagnostico: intercambia el pin de datos del I2S entre DOUT y DIN.
void swapDataPin();

}  // namespace audio
