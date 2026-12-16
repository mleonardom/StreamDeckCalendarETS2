// Iconos de las teclas: /icons/<nombre>.bin, 80x80 en RGB565 con el byte BAJO
// primero (uint16_t nativo del ESP32; 12 800 bytes, sin cabecera). El canvas
// tiene setSwapBytes(true), asi que pushImage les da la vuelta al copiarlos al
// sprite: no hay que convertir nada en la placa.
//
// Se leen de LittleFS la primera vez que hacen falta y se quedan en PSRAM (8 MB
// dan para cientos). La app hace el reescalado; aqui no se procesa nada.
#pragma once

#include <Arduino.h>

namespace icons {

constexpr int16_t kSize = 80;
constexpr size_t kBytes = size_t(kSize) * kSize * 2;

// Pixeles del icono, o nullptr si no existe o no mide lo que debe. El puntero
// vale hasta el siguiente clear().
const uint16_t* get(const char* name);

// Olvida todo: tras subir iconos nuevos o una configuracion nueva.
void clear();

}  // namespace icons
