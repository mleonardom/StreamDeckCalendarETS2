// Mensajes de la tarea de red (core 0) hacia la interfaz (core 1).
//
// Regla heredada de MultyDeskV2: por aqui solo cruzan structs planos y ya
// interpretados. WiFiManager, PubSubClient, HTTPClient y JsonDocument se quedan
// enteros del lado de la red, asi que la interfaz no necesita ningun mutex.
//
// Los dos juegos de eventos (escritorio y tablero) viajan por la MISMA cola:
// la interfaz esta siempre viva aunque su personalidad no este en pantalla, y
// necesita, por ejemplo, tener el calendario al dia para cuando le toque salir.
#pragma once

#include <Arduino.h>

#include "model/Ets2State.h"
#include "model/HolidayStore.h"
#include "model/SceneStore.h"

enum class NetEventType : uint8_t {
  // --- Comunes -------------------------------------------------------------
  WifiStatus,
  Portal,   // WiFiManager abrio el portal cautivo
  Message,  // texto para la franja de estado

  // --- Escritorio ----------------------------------------------------------
  MqttStatus,
  TimeSynced,
  Climate,
  HolidaysUpdated,
  ScenesUpdated,
  ThemeCommand,
  AmPmCommand,
  ScenePublishResult,

  // --- Tablero -------------------------------------------------------------
  Link,          // cambio de LinkState con el servidor de telemetria
  DashConfig,    // el usuario cambio host/puerto en el portal: hay que persistirlo
};

struct NetEvent {
  NetEventType type = NetEventType::Message;

  bool connected = false;
  float temperature = 0.0f;
  float humidity = 0.0f;

  uint8_t countryIndex = 0;
  holidays::CountryHolidays holidays;

  scenes::SceneSet scenes;

  int8_t theme = -1;  // -1 automatico, 0 claro, 1 oscuro
  bool ampm = false;

  uint8_t sceneIndex = 0;
  bool ok = false;

  LinkState link = LinkState::Boot;
  uint16_t port = 0;
  char host[40] = "";

  char text[40] = "";
};

// Ordenes de la interfaz hacia la red (publicaciones MQTT del escritorio).
enum class UiCommandType : uint8_t {
  PublishScene,
  PublishTheme,
  PublishAmPm,
  PublishDeck,  // tecla MQTT de la Deck: payload a displays/deck/<id>
};

struct UiCommand {
  UiCommandType type;
  uint8_t sceneIndex;
  char payload[40];
};
