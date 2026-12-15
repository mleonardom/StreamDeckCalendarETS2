// Paleta del tablero de camion.
//
// Vive en su propio espacio de nombres, aparte de core/Theme.h, porque las dos
// personalidades del firmware tienen necesidades opuestas:
//
//   - El escritorio (Theme) alterna claro/oscuro y por eso es una struct con un
//     puntero al tema activo: los colores se eligen en tiempo de ejecucion.
//   - El tablero (esto) siempre es oscuro -- un cuadro de mandos se lee sobre
//     fondo negro y punto --, asi que son constexpr y el compilador las mete
//     como inmediatos.
//
// Los colores de testigo son los convencionales de un salpicadero: verde para
// lo que esta simplemente activo, azul para las largas, ambar para avisos y
// rojo para lo que exige parar.
#pragma once

#include <Arduino.h>

namespace cluster {

// ---- Fondo y superficies --------------------------------------------------
constexpr uint16_t kBg = 0x1082;         // #101010, negro de cuadro
constexpr uint16_t kPanel = 0x2124;      // relleno de cajas y pastillas
constexpr uint16_t kPanelEdge = 0x4208;  // borde de cajas
constexpr uint16_t kTrack = 0x3186;      // canal vacio de barras y arcos

// ---- Texto ----------------------------------------------------------------
constexpr uint16_t kText = 0xEF5D;      // blanco suavizado
constexpr uint16_t kTextDim = 0x8410;   // etiquetas
constexpr uint16_t kTextFaint = 0x5AEB; // dato sin enlace (ultimo valor valido)

// ---- Acentos --------------------------------------------------------------
constexpr uint16_t kAmber = 0xFD20;   // acento principal, avisos
constexpr uint16_t kGreen = 0x37E0;   // intermitentes, activo
constexpr uint16_t kBlue = 0x2D7F;    // luces largas
constexpr uint16_t kRed = 0xF800;     // alarma, zona roja, freno de mano
constexpr uint16_t kCyan = 0x75B9;
constexpr uint16_t kWhite = 0xFFFF;

// ---- Roles ----------------------------------------------------------------
constexpr uint16_t kSpeedArc = 0x05FF;      // arco de velocidad, cian vivo
constexpr uint16_t kSpeedArcHead = 0xFFFF;  // segmento de cabeza (hace de aguja)
constexpr uint16_t kRpm = 0x37E0;
constexpr uint16_t kRpmRedline = 0xF800;
constexpr uint16_t kFuel = 0x75B9;
constexpr uint16_t kFuelLow = 0xFD20;
constexpr uint16_t kCruise = 0x37E0;

// Oscurece un RGB565 al `percent` % de su intensidad, separando los canales.
// Portado de MultyDeskV2/src/ui/SceneButton.cpp.
constexpr uint16_t darken(uint16_t c, uint8_t percent) {
  return uint16_t((((c >> 11) & 0x1F) * percent / 100) << 11 |
                  (((c >> 5) & 0x3F) * percent / 100) << 5 |
                  ((c & 0x1F) * percent / 100));
}

}  // namespace cluster
