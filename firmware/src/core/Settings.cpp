#include "core/Settings.h"

#include <Preferences.h>

#include "Defaults.h"

namespace settings {
namespace {

// Espacio propio del proyecto. La placa es nueva, asi que de todos modos el
// NVS arranca vacio: la config se rellena desde el portal de WiFiManager.
constexpr const char* kNamespace = "sdeck";
constexpr const char* kKeyConfig = "config";
// 2: se anade el volumen. Un blob de la version 1 se descarta (vuelven los
// valores por defecto, con el tema en automatico).
constexpr uint32_t kBlobVersion = 2;

struct ConfigBlob {
  uint32_t version;
  Config config;
};

Config g_config;

char g_topicTemp[48];
char g_topicHum[48];
char g_topicTheme[48];
char g_topicAmPm[48];
char g_topicScenes[48];
char g_topicDeck[48];

void applyDefaults() {
  strlcpy(g_config.deviceName, defaults::kDeviceName, sizeof(g_config.deviceName));
  strlcpy(g_config.deviceId, defaults::kDeviceId, sizeof(g_config.deviceId));
  strlcpy(g_config.mqttServer, defaults::kMqttServer, sizeof(g_config.mqttServer));
  g_config.mqttPort = defaults::kMqttPort;
  strlcpy(g_config.mqttUser, defaults::kMqttUser, sizeof(g_config.mqttUser));
  strlcpy(g_config.mqttPass, defaults::kMqttPass, sizeof(g_config.mqttPass));
  g_config.theme = -1;
  g_config.ampm = false;
  g_config.brightnessMax = defaults::kBrightnessMax;
  g_config.brightnessMin = defaults::kBrightnessMin;
  g_config.volume = defaults::kVolume;
}

void buildTopics() {
  snprintf(g_topicTemp, sizeof(g_topicTemp), "displays/temp/%s", g_config.deviceId);
  snprintf(g_topicHum, sizeof(g_topicHum), "displays/humid/%s", g_config.deviceId);
  snprintf(g_topicTheme, sizeof(g_topicTheme), "displays/confs/theme/%s",
           g_config.deviceId);
  snprintf(g_topicAmPm, sizeof(g_topicAmPm), "displays/confs/ampm_mode/%s",
           g_config.deviceId);
  // Antes era displays/confs/scenes a secas, compartido con el resto de
  // pantallas. Con el indice detras cada una lleva sus propios botones.
  snprintf(g_topicScenes, sizeof(g_topicScenes), "displays/confs/scenes/%s",
           g_config.deviceId);
  snprintf(g_topicDeck, sizeof(g_topicDeck), "displays/deck/%s", g_config.deviceId);
}

}  // namespace

void begin() {
  applyDefaults();

  Preferences prefs;
  if (prefs.begin(kNamespace, /*readOnly=*/true)) {
    ConfigBlob blob{};
    if (prefs.getBytes(kKeyConfig, &blob, sizeof(blob)) == sizeof(blob) &&
        blob.version == kBlobVersion) {
      g_config = blob.config;
      // Blindaje por si el blob viniera truncado o corrupto.
      g_config.deviceName[sizeof(g_config.deviceName) - 1] = '\0';
      g_config.deviceId[sizeof(g_config.deviceId) - 1] = '\0';
      g_config.mqttServer[sizeof(g_config.mqttServer) - 1] = '\0';

      // Las credenciales del broker vienen SIEMPRE de secrets.h, nunca de NVS.
      // Persistirlas crea una trampa: un binario compilado sin secrets.h deja
      // guardado un usuario vacio que despues gana a la version correcta, y el
      // sintoma es un rechazo del broker sin relacion aparente con el codigo.
      // Ademas evita dejar la contrasena escrita en el flash de datos.
      strlcpy(g_config.mqttUser, defaults::kMqttUser, sizeof(g_config.mqttUser));
      strlcpy(g_config.mqttPass, defaults::kMqttPass, sizeof(g_config.mqttPass));
    }

    prefs.end();
  }

  buildTopics();
  Serial.printf("[settings] dispositivo '%s' id '%s' broker %s:%u usuario '%s'\n",
                g_config.deviceName, g_config.deviceId, g_config.mqttServer,
                g_config.mqttPort, g_config.mqttUser);
  if (g_config.mqttUser[0] == '\0') {
    // Si el broker pide autenticacion esto acaba en un estado 5 silencioso, y
    // cuesta relacionarlo con un secrets.h que no se compilo.
    Serial.println(
        "[settings] AVISO: sin usuario MQTT. Crea include/secrets.h a partir de "
        "secrets.example.h y recompila en limpio.");
  }
}

void save() {
  ConfigBlob blob{};
  blob.version = kBlobVersion;
  blob.config = g_config;
  // Las credenciales no se escriben en NVS (ver begin()).
  blob.config.mqttUser[0] = '\0';
  blob.config.mqttPass[0] = '\0';

  Preferences prefs;
  if (!prefs.begin(kNamespace, /*readOnly=*/false)) return;
  prefs.putBytes(kKeyConfig, &blob, sizeof(blob));
  prefs.end();
  buildTopics();
}

const Config& config() { return g_config; }
Config& mutableConfig() { return g_config; }

void factoryReset() {
  Preferences prefs;
  if (prefs.begin(kNamespace, /*readOnly=*/false)) {
    prefs.clear();
    prefs.end();
  }
  applyDefaults();
  buildTopics();
  Serial.println("[settings] configuracion borrada");
}

const char* topicTemperature() { return g_topicTemp; }
const char* topicHumidity() { return g_topicHum; }
const char* topicTheme() { return g_topicTheme; }
const char* topicAmPm() { return g_topicAmPm; }
const char* topicScenes() { return g_topicScenes; }
const char* topicDeck() { return g_topicDeck; }

}  // namespace settings
