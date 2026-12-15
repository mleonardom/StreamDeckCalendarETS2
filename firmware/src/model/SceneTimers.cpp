#include "model/SceneTimers.h"

namespace scenetimers {
namespace {

struct Slot {
  uint32_t startAt;  // para saber la fraccion consumida, no solo lo que queda
  uint32_t endAt;
  bool on;
};

Slot g_slots[scenes::kCount] = {};

// Comparacion con signo sobre la diferencia, nunca `now >= endAt` a pelo: asi el
// desbordamiento de millis() a los 49 dias no adelanta ni retrasa un disparo.
inline bool reached(uint32_t now, uint32_t when) { return int32_t(now - when) >= 0; }

}  // namespace

bool start(uint8_t index, uint32_t now) {
  if (index >= scenes::kCount) return false;
  const uint16_t secs = scenes::scene(index).timerSec;
  if (secs == 0) return false;

  Slot& s = g_slots[index];
  s.startAt = now;
  s.endAt = now + uint32_t(secs) * 1000ul;
  s.on = true;
  Serial.printf("[scenes] '%s' armada, %u s\n", scenes::scene(index).label, secs);
  return true;
}

bool cancel(uint8_t index) {
  if (index >= scenes::kCount || !g_slots[index].on) return false;
  g_slots[index].on = false;
  Serial.printf("[scenes] '%s' cancelada\n", scenes::scene(index).label);
  return true;
}

void cancelAll() {
  for (Slot& s : g_slots) s.on = false;
}

bool active(uint8_t index) { return index < scenes::kCount && g_slots[index].on; }

uint16_t remaining(uint8_t index, uint32_t now) {
  if (!active(index)) return 0;
  const int32_t left = int32_t(g_slots[index].endAt - now);
  if (left <= 0) return 0;
  return uint16_t((uint32_t(left) + 999ul) / 1000ul);
}

uint16_t remainingPerMille(uint8_t index, uint32_t now) {
  if (!active(index)) return 0;
  const Slot& s = g_slots[index];
  const uint32_t total = s.endAt - s.startAt;
  if (total == 0) return 0;

  const int32_t left = int32_t(s.endAt - now);
  if (left <= 0) return 0;

  const uint32_t pm = uint32_t(left) * 1000ul / total;
  return pm > 1000ul ? uint16_t(1000) : uint16_t(pm);
}

uint8_t tick(uint32_t now) {
  uint8_t fired = 0;
  for (uint8_t i = 0; i < scenes::kCount; ++i) {
    if (!g_slots[i].on || !reached(now, g_slots[i].endAt)) continue;
    g_slots[i].on = false;
    fired |= uint8_t(1u << i);
  }
  return fired;
}

}  // namespace scenetimers
