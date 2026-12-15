// Las 4 escenas domoticas que llegan por MQTT.
//
// Payload real (test/fixtures/displays_confs_scenes.json):
//   {"scenes":[{"label":"Trabajo","value":"OFFICE"}, ...]}
//
// "timer" es opcional y va en SEGUNDOS:
//   {"label":"Apagar","timer":30,"value":"ALLOFF"}
//
// Con el, pulsar el boton no publica nada: arranca una cuenta atras en el propio
// aparato (model/SceneTimers) y solo al llegar a cero se publica el "value". Sin
// el, se publica al momento, que es como se ha comportado siempre.
//
// El proyecto anterior hacia `_scenesDoc = scenesDoc;`, copiando el
// JsonDocument entero y manteniendolo vivo para siempre. Aqui se copia a
// structs planos al recibirlo y el JSON se descarta.
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

namespace scenes {

constexpr uint8_t kCount = 4;
constexpr size_t kLabelLen = 20;
constexpr size_t kValueLen = 32;

struct Scene {
  char label[kLabelLen];
  char value[kValueLen];
  uint16_t timerSec;  // 0 = se ejecuta al momento
  bool valid;
};

struct SceneSet {
  Scene items[kCount];
  uint8_t count;
};

// Devuelve false y deja el estado intacto si el payload no sirve.
bool parse(const uint8_t* payload, size_t length, SceneSet& out);

bool set(const SceneSet& data);  // true si cambio algo
const Scene& scene(uint8_t index);
uint8_t count();

}  // namespace scenes
