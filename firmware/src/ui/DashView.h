// Lo que las paginas necesitan para pintar: el estado ya degradado, suavizado
// y con las fases de parpadeo resueltas. Las paginas no miran el reloj ni
// deciden politicas; solo dibujan lo que hay aqui.
#pragma once

#include <Arduino.h>

#include "model/Ets2State.h"

// Zonas repintables. Cada pagina dibuja solo las que se le piden.
namespace zone {
constexpr uint32_t kNavLeft = 1u << 0;
constexpr uint32_t kNavRight = 1u << 1;
constexpr uint32_t kSpeed = 1u << 2;   // la cifra
constexpr uint32_t kArc = 1u << 3;     // el arco y, con el, la cifra
constexpr uint32_t kRpm = 1u << 4;
constexpr uint32_t kGear = 1u << 5;
constexpr uint32_t kCruise = 1u << 6;
constexpr uint32_t kLimit = 1u << 7;
constexpr uint32_t kFuel = 1u << 8;
constexpr uint32_t kRange = 1u << 9;
constexpr uint32_t kEta = 1u << 10;
constexpr uint32_t kDist = 1u << 11;
constexpr uint32_t kPager = 1u << 12;
constexpr uint32_t kFrame = 1u << 13;

constexpr uint32_t kTellShift = 16;
constexpr uint32_t kTell(int i) { return 1u << (kTellShift + i); }
constexpr uint32_t kAllTell = 0x03FF0000u;  // los 10 testigos

constexpr uint32_t kAll = 0xFFFFFFFFu;
}  // namespace zone

struct DashView {
  const Ets2State* s = nullptr;
  LinkState link = LinkState::Boot;

  // Politicas de degradacion, ya resueltas por Dashboard.
  bool stale = false;  // >kStaleMs sin datos: TODOS los testigos apagados
  bool dead = false;   // >kDeadMs: los numeros pasan a "--"

  bool blinkOn = false;  // fase del parpadeo de los intermitentes (~1,4 Hz)
  bool alertOn = false;  // fase del parpadeo de las alertas (2 Hz)

  // 0 sin exceso, 1 aro del limite, 2 ademas digitos en rojo, 3 ademas marco.
  uint8_t overLevel = 0;

  // Valores suavizados para el arco y la barra de RPM: sin esto la aguja
  // tiembla con el ruido de muestreo a 10 Hz.
  uint16_t speedShown = 0;
  uint16_t rpmShown = 0;
  uint8_t rpmPct = 0;
};
