#include "model/SceneStore.h"

#include "Defaults.h"

namespace scenes {
namespace {

SceneSet g_set = {};

}  // namespace

bool parse(const uint8_t* payload, size_t length, SceneSet& out) {
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, payload, length);
  if (err) {
    Serial.printf("[scenes] JSON invalido: %s\n", err.c_str());
    return false;
  }

  JsonArray arr = doc["scenes"].as<JsonArray>();
  if (arr.isNull()) {
    Serial.println("[scenes] falta el array 'scenes'");
    return false;
  }

  SceneSet parsed{};
  for (JsonObject item : arr) {
    if (parsed.count >= kCount) break;
    const char* label = item["label"] | "";
    const char* value = item["value"] | "";
    if (label[0] == '\0' && value[0] == '\0') continue;
    Scene& s = parsed.items[parsed.count];
    strlcpy(s.label, label, kLabelLen);
    strlcpy(s.value, value, kValueLen);

    // El campo es opcional; ausente, negativo o disparatado significa "al
    // momento". Se lee en long y no en uint16_t a proposito: asi un 100000 se
    // detecta y se descarta en vez de darse la vuelta a 34464.
    const long timer = item["timer"] | 0L;
    if (timer > defaults::kSceneTimerMaxSec) {
      Serial.printf("[scenes] '%s': timer de %ld s fuera de rango, se ignora\n", s.label, timer);
      s.timerSec = 0;
    } else {
      s.timerSec = timer > 0 ? uint16_t(timer) : 0;
    }

    s.valid = true;
    ++parsed.count;
  }

  if (parsed.count == 0) {
    Serial.println("[scenes] ninguna escena utilizable, se conserva lo anterior");
    return false;
  }

  out = parsed;
  Serial.printf("[scenes] %u escenas\n", parsed.count);
  for (uint8_t i = 0; i < parsed.count; ++i) {
    const Scene& s = parsed.items[i];
    if (s.timerSec != 0) Serial.printf("[scenes]   %u '%s' con %u s\n", i, s.label, s.timerSec);
  }
  return true;
}

bool set(const SceneSet& data) {
  if (memcmp(&g_set, &data, sizeof(SceneSet)) == 0) return false;
  g_set = data;
  return true;
}

const Scene& scene(uint8_t index) {
  static const Scene kEmpty = {};
  return index < kCount ? g_set.items[index] : kEmpty;
}

uint8_t count() { return g_set.count; }

}  // namespace scenes
