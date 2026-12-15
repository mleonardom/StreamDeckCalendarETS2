#include "net/NetTask.h"

#include <PubSubClient.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <esp_heap_caps.h>

#include "Defaults.h"
#include "Pins.h"
#include "core/DashSettings.h"
#include "core/Settings.h"
#include "hw/Htu21d.h"
#include "model/Ets2Client.h"
#include "model/HolidayParser.h"
#include "model/TimeService.h"

namespace net {
namespace {

QueueHandle_t g_events = nullptr;
QueueHandle_t g_commands = nullptr;

// Buzon de un solo hueco, no una cola FIFO: el estado de telemetria es una
// INSTANTANEA, no una secuencia de mensajes. Si la interfaz va lenta interesa
// que se salte cuadros y pinte el ultimo, no que arrastre estados rancios.
QueueHandle_t g_stateMbox = nullptr;

WiFiClient g_wifiClient;
PubSubClient g_mqtt(g_wifiClient);
Htu21d g_htu;

Ets2State g_state;  // solo lo toca esta tarea
volatile LinkState g_link = LinkState::Boot;

bool g_forcePortal = false;
bool g_mqttWasConnected = false;
uint32_t g_lastMqttAttempt = 0;
uint32_t g_lastSensorRead = 0;
uint32_t g_lastPoll = 0;
bool g_timeAnnounced = false;

constexpr uint32_t kMqttRetryMs = 5000;

void post(const NetEvent& ev) {
  if (g_events == nullptr) return;
  // Nunca se espera: si la interfaz va retrasada se pierde el evento mas viejo
  // antes que bloquear la red.
  if (xQueueSend(g_events, &ev, 0) != pdTRUE) {
    NetEvent discard;
    xQueueReceive(g_events, &discard, 0);
    xQueueSend(g_events, &ev, 0);
  }
}

void postSimple(NetEventType type) {
  NetEvent ev{};
  ev.type = type;
  post(ev);
}

void postStatus(NetEventType type, bool connected, const char* text) {
  NetEvent ev{};
  ev.type = type;
  ev.connected = connected;
  if (text != nullptr) strlcpy(ev.text, text, sizeof(ev.text));
  post(ev);
}

// ---------------------------------------------------------------------------
// MQTT (escritorio)
// ---------------------------------------------------------------------------

void onMqttMessage(char* topic, byte* payload, unsigned int length) {
  for (uint8_t i = 0; i < holidays::kCountries; ++i) {
    if (strcmp(topic, defaults::kTopicHolidays[i]) != 0) continue;
    NetEvent ev{};
    ev.type = NetEventType::HolidaysUpdated;
    ev.countryIndex = i;
    if (holidays::parse(payload, length, ev.holidays)) post(ev);
    return;
  }

  if (strcmp(topic, settings::topicScenes()) == 0) {
    NetEvent ev{};
    ev.type = NetEventType::ScenesUpdated;
    if (scenes::parse(payload, length, ev.scenes)) post(ev);
    return;
  }

  if (strcmp(topic, settings::topicTheme()) == 0) {
    char buf[8] = {};
    strlcpy(buf, reinterpret_cast<const char*>(payload), min(length + 1u, sizeof(buf)));
    NetEvent ev{};
    ev.type = NetEventType::ThemeCommand;
    // El productor manda 1 = claro, 2 = oscuro, -1 = automatico.
    ev.theme = int8_t(atoi(buf) - 1);
    post(ev);
    return;
  }

  if (strcmp(topic, settings::topicAmPm()) == 0) {
    char buf[8] = {};
    strlcpy(buf, reinterpret_cast<const char*>(payload), min(length + 1u, sizeof(buf)));
    NetEvent ev{};
    ev.type = NetEventType::AmPmCommand;
    ev.ampm = strcmp(buf, "OFF") != 0;
    post(ev);
    return;
  }
}

void subscribeAll() {
  for (uint8_t i = 0; i < holidays::kCountries; ++i) {
    g_mqtt.subscribe(defaults::kTopicHolidays[i]);
  }
  g_mqtt.subscribe(settings::topicScenes());
  g_mqtt.subscribe(settings::topicTheme());
  g_mqtt.subscribe(settings::topicAmPm());
}

void mqttConnect() {
  if (millis() - g_lastMqttAttempt < kMqttRetryMs) return;
  g_lastMqttAttempt = millis();

  char clientId[40];
  snprintf(clientId, sizeof(clientId), "%s-%04X", settings::config().deviceName,
           uint16_t(ESP.getEfuseMac()));

  const settings::Config& cfg = settings::config();
  const bool ok = cfg.mqttUser[0] != '\0' ? g_mqtt.connect(clientId, cfg.mqttUser, cfg.mqttPass)
                                          : g_mqtt.connect(clientId);

  if (ok) {
    Serial.printf("[mqtt] conectado a %s:%u como '%s'\n", cfg.mqttServer, cfg.mqttPort, clientId);
    subscribeAll();
    postStatus(NetEventType::MqttStatus, true, nullptr);
    g_mqttWasConnected = true;
    return;
  }

  // Se registra SIEMPRE el fallo, tambien el primero: si solo se avisara tras
  // haber estado conectado, un broker mal configurado fallaria en silencio.
  Serial.printf("[mqtt] fallo conectando a %s:%u (estado %d, usuario '%s')\n", cfg.mqttServer,
                cfg.mqttPort, g_mqtt.state(), cfg.mqttUser);
  if (g_mqttWasConnected) {
    postStatus(NetEventType::MqttStatus, false, "sin broker");
    g_mqttWasConnected = false;
  }
}

void handleCommands() {
  UiCommand cmd;
  while (xQueueReceive(g_commands, &cmd, 0) == pdTRUE) {
    bool ok = false;
    switch (cmd.type) {
      case UiCommandType::PublishScene:
        ok = g_mqtt.publish(defaults::kTopicLightsScene, cmd.payload, true);
        {
          NetEvent ev{};
          ev.type = NetEventType::ScenePublishResult;
          ev.sceneIndex = cmd.sceneIndex;
          ev.ok = ok;
          post(ev);
        }
        break;
      case UiCommandType::PublishTheme:
        g_mqtt.publish(settings::topicTheme(), cmd.payload, true);
        break;
      case UiCommandType::PublishAmPm:
        g_mqtt.publish(settings::topicAmPm(), cmd.payload, true);
        break;
      case UiCommandType::PublishDeck:
        // Sin retain: es un evento ("se pulso"), no un estado.
        ok = g_mqtt.publish(settings::topicDeck(), cmd.payload, false);
        Serial.printf("[mqtt] deck -> %s '%s' %s\n", settings::topicDeck(), cmd.payload,
                      ok ? "ok" : "FALLO");
        break;
    }
  }
}

void readSensor() {
  // La primera lectura se hace en cuanto el sensor esta listo; si se esperara
  // al intervalo completo, el clima tardaria 30 s en aparecer tras cada
  // arranque y se quedaria en "--.-" mientras tanto.
  if (g_lastSensorRead != 0 && millis() - g_lastSensorRead < defaults::kSensorIntervalMs) return;
  g_lastSensorRead = millis();

  float t = 0.0f, h = 0.0f;
  if (!g_htu.read(&t, &h)) return;

  NetEvent ev{};
  ev.type = NetEventType::Climate;
  ev.temperature = t;
  ev.humidity = h;
  post(ev);

  if (g_mqtt.connected()) {
    char buf[16];
    snprintf(buf, sizeof(buf), "%.1f", t);
    g_mqtt.publish(settings::topicTemperature(), buf);
    snprintf(buf, sizeof(buf), "%.0f", h);
    g_mqtt.publish(settings::topicHumidity(), buf);
  }
}

// ---------------------------------------------------------------------------
// Telemetria (tablero)
// ---------------------------------------------------------------------------

const char* linkName(LinkState l) {
  switch (l) {
    case LinkState::NoWifi: return "SIN WIFI";
    case LinkState::ServerDown: return "SERVIDOR CAIDO";
    case LinkState::GameOff: return "ETS2 CERRADO";
    case LinkState::Paused: return "EN PAUSA";
    case LinkState::Driving: return "CONECTADO";
    default: return "ARRANCANDO";
  }
}

void setLink(LinkState l) {
  if (l == g_link) return;
  Serial.printf("[ets2] enlace: %s\n", linkName(l));
  g_link = l;

  NetEvent ev{};
  ev.type = NetEventType::Link;
  ev.link = l;
  post(ev);
}

void pollTelemetry() {
  // El sondeo bloquea unos 25 ms; se hace a su propia cadencia, no en cada
  // vuelta del bucle de la tarea.
  if (millis() - g_lastPoll < ets2::nextDelayMs(g_link)) return;
  g_lastPoll = millis();

  const LinkState l = ets2::poll(g_state);
  setLink(l);

  // El estado solo se publica cuando hay datos frescos. En GameOff/Paused la
  // interfaz conserva el ultimo valido y decide como degradarlo segun la
  // antiguedad de state.stamp.
  if (l == LinkState::Driving) xQueueOverwrite(g_stateMbox, &g_state);
}

// ---------------------------------------------------------------------------
// Tarea
// ---------------------------------------------------------------------------

void task(void* /*arg*/) {
  WiFiManager wm;
  wm.setConfigPortalTimeout(300);
  wm.setAPCallback([](WiFiManager* m) {
    postStatus(NetEventType::Portal, false, "configura la red");
    Serial.printf("[wifi] portal abierto: %s\n", m->getConfigPortalSSID().c_str());
  });

  // El portal configura las dos personalidades de una vez.
  char mqttPortStr[8];
  snprintf(mqttPortStr, sizeof(mqttPortStr), "%u", settings::config().mqttPort);
  char ets2PortStr[8];
  snprintf(ets2PortStr, sizeof(ets2PortStr), "%u", dashcfg::config().port);

  WiFiManagerParameter pServer("server", "Broker MQTT", settings::config().mqttServer, 40);
  WiFiManagerParameter pPort("port", "Puerto del broker", mqttPortStr, 6);
  WiFiManagerParameter pId("id", "Indice del dispositivo", settings::config().deviceId, 7);
  // Acepta nombre de host, no solo IP: asi el tablero sobrevive a un cambio de
  // concesion DHCP en el PC del juego.
  WiFiManagerParameter pEts2("ets2", "PC con ETS2 (IP o nombre)", dashcfg::config().host, 39);
  WiFiManagerParameter pEts2Port("ets2p", "Puerto de telemetria", ets2PortStr, 6);

  wm.addParameter(&pServer);
  wm.addParameter(&pPort);
  wm.addParameter(&pId);
  wm.addParameter(&pEts2);
  wm.addParameter(&pEts2Port);

  postStatus(NetEventType::WifiStatus, false, "conectando");

  const bool connected = g_forcePortal ? wm.startConfigPortal(settings::config().deviceName)
                                       : wm.autoConnect(settings::config().deviceName);

  if (connected) {
    // Guardar solo lo que el portal haya devuelto distinto. NVS tiene ciclos de
    // borrado finitos y el portal reenvia todos los campos siempre.
    bool changed = false;
    settings::Config& cfg = settings::mutableConfig();
    if (strcmp(pServer.getValue(), cfg.mqttServer) != 0) {
      strlcpy(cfg.mqttServer, pServer.getValue(), sizeof(cfg.mqttServer));
      changed = true;
    }
    const uint16_t newPort = uint16_t(atoi(pPort.getValue()));
    if (newPort != 0 && newPort != cfg.mqttPort) {
      cfg.mqttPort = newPort;
      changed = true;
    }
    if (pId.getValue()[0] != '\0' && strcmp(pId.getValue(), cfg.deviceId) != 0) {
      strlcpy(cfg.deviceId, pId.getValue(), sizeof(cfg.deviceId));
      changed = true;
    }
    if (changed) settings::save();

    // dashcfg tiene su propio espacio de NVS y sus setters ya comparan antes de
    // escribir, asi que basta con pasarles el valor.
    if (pEts2.getValue()[0] != '\0') dashcfg::setHost(pEts2.getValue());
    const uint16_t ets2Port = uint16_t(atoi(pEts2Port.getValue()));
    if (ets2Port != 0) dashcfg::setPort(ets2Port);

    Serial.printf("[wifi] conectado, IP %s\n", WiFi.localIP().toString().c_str());
    postStatus(NetEventType::WifiStatus, true, nullptr);

    timeservice::begin();

    g_mqtt.setServer(settings::config().mqttServer, settings::config().mqttPort);
    g_mqtt.setCallback(onMqttMessage);
    g_mqtt.setBufferSize(2048);  // los payloads de festivos rondan los 210 B
  } else {
    Serial.println("[wifi] sin conexion");
    postStatus(NetEventType::WifiStatus, false, "sin WiFi");
  }

  ets2::begin(dashcfg::config().host, dashcfg::config().port, dashcfg::config().useMiles);
  g_htu.begin();  // bus I2C compartido, ya arrancado por main

  for (;;) {
    if (WiFi.status() == WL_CONNECTED) {
      if (!g_mqtt.connected()) {
        mqttConnect();
      } else {
        g_mqtt.loop();
        handleCommands();
      }

      if (!g_timeAnnounced && time(nullptr) > 1609459200) {
        g_timeAnnounced = true;
        postSimple(NetEventType::TimeSynced);
      }

      pollTelemetry();
    } else {
      setLink(LinkState::NoWifi);
    }

    readSensor();

#ifdef PERF_LOG
    static uint32_t lastPerf = 0;
    if (millis() - lastPerf > 5000) {
      lastPerf = millis();
      Serial.printf("[perf] http=%lu ms json=%lu ms | heap=%u mayor=%u\n", ets2::lastHttpMs(),
                    ets2::lastParseMs(), ESP.getFreeHeap(),
                    heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    }
#endif

    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

}  // namespace

void begin(bool forcePortal) {
  g_forcePortal = forcePortal;
  g_events = xQueueCreate(8, sizeof(NetEvent));
  g_commands = xQueueCreate(8, sizeof(UiCommand));
  g_stateMbox = xQueueCreate(1, sizeof(Ets2State));

  // Core 0: el core 1 queda entero para el render y el tactil.
  xTaskCreatePinnedToCore(task, "net", 8192, nullptr, 1, nullptr, 0);
}

bool pollEvent(NetEvent* out) {
  if (g_events == nullptr) return false;
  return xQueueReceive(g_events, out, 0) == pdTRUE;
}

bool sendCommand(const UiCommand& cmd) {
  if (g_commands == nullptr) return false;
  return xQueueSend(g_commands, &cmd, 0) == pdTRUE;
}

bool takeState(Ets2State* out) {
  if (g_stateMbox == nullptr) return false;
  return xQueueReceive(g_stateMbox, out, 0) == pdTRUE;
}

LinkState link() { return g_link; }

}  // namespace net
