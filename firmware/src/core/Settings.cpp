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
// 3: brightnessOffset al final (duro un dia). 4: ese campo pasa a ser
// lightGain, la compensacion del sensor. Los blobs 2 y 3 se MIGRAN: son un
// prefijo del nuevo, y descartarlos perderia el servidor MQTT y el id que se
// pusieron en el portal. El campo nuevo empieza a 0 (el de la 3 significaba
// otra cosa).
// 5: brillo manual (brightnessManual, brightnessManualPct) al final. La 4 se
// migra conservando lightGain.
// 6: mismo formato; solo cambia el valor por defecto de brightnessMin (15 ->
// 25), que pasa a ser el minimo con la barra de AUTO en x1. La 5 se migra
// entera menos ese campo.
constexpr uint32_t kBlobVersion = 6;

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
  g_config.lightGain = 0;
  g_config.brightnessManual = false;
  g_config.brightnessManualPct = 80;
}

// Lee el blob guardado. Acepta la version actual y las 2 a 5.
bool loadBlob(Preferences& prefs) {
  uint8_t raw[sizeof(ConfigBlob) + 16] = {};
  const size_t len = prefs.getBytesLength(kKeyConfig);
  if (len < sizeof(uint32_t) || len > sizeof(raw)) return false;
  if (prefs.getBytes(kKeyConfig, raw, len) != len) return false;

  uint32_t version;
  memcpy(&version, raw, sizeof(version));
  constexpr size_t kAt = offsetof(ConfigBlob, config);
  if (version == kBlobVersion && len == sizeof(ConfigBlob)) {
    memcpy(&g_config, raw + kAt, sizeof(Config));
    return true;
  }
  if (version >= 2 && version < kBlobVersion && len > kAt) {
    // Solo la parte comun; lo nuevo se queda con su valor por defecto. La 3
    // tenia en el sitio de lightGain un campo con otro significado: fuera.
    const size_t common = version == 5   ? sizeof(Config)
                          : version == 4 ? offsetof(Config, brightnessManual)
                                         : offsetof(Config, lightGain);
    const size_t n = min(len - kAt, common);
    memcpy(&g_config, raw + kAt, n);
    g_config.brightnessMin = defaults::kBrightnessMin;
    Serial.printf("[settings] configuracion v%u migrada a v%u\n", unsigned(version),
                  unsigned(kBlobVersion));
    return true;
  }
  return false;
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
    if (loadBlob(prefs)) {
      // Blindaje por si el blob viniera truncado o corrupto.
      g_config.deviceName[sizeof(g_config.deviceName) - 1] = '\0';
      g_config.deviceId[sizeof(g_config.deviceId) - 1] = '\0';
      g_config.mqttServer[sizeof(g_config.mqttServer) - 1] = '\0';
      if (g_config.volume > 100) g_config.volume = defaults::kVolume;
      if (g_config.lightGain < -8 || g_config.lightGain > 16) g_config.lightGain = 0;
      if (g_config.brightnessManualPct < 5 || g_config.brightnessManualPct > 100) {
        g_config.brightnessManualPct = 80;
      }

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
