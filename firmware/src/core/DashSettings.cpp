#include "core/DashSettings.h"

#include <Preferences.h>
#include <string.h>

#include "Defaults.h"

namespace dashcfg {
namespace {

Preferences g_prefs;
Config g_config;

constexpr const char* kNamespace = "ets2";

}  // namespace

void begin() {
  g_prefs.begin(kNamespace, false);

  String host = g_prefs.getString("host", defaults::kTelemetryHost);
  strncpy(g_config.host, host.c_str(), sizeof(g_config.host) - 1);
  g_config.host[sizeof(g_config.host) - 1] = '\0';

  g_config.port = g_prefs.getUShort("port", defaults::kTelemetryPort);
  g_config.useMiles = g_prefs.getBool("miles", defaults::kUseMiles);
  g_config.page = g_prefs.getUChar("page", 0);
  if (g_config.page > 2) g_config.page = 0;

  Serial.printf("[dashcfg] telemetria http://%s:%u%s | %s | pagina %u\n", g_config.host,
                g_config.port, defaults::kTelemetryPath, g_config.useMiles ? "millas" : "km",
                g_config.page);
}

const Config& config() { return g_config; }

// Solo se escribe si el valor cambia: NVS tiene ciclos de borrado finitos y el
// portal de WiFiManager reenvia todos los campos aunque no se toque ninguno.
void setHost(const char* host) {
  if (strncmp(g_config.host, host, sizeof(g_config.host)) == 0) return;
  strncpy(g_config.host, host, sizeof(g_config.host) - 1);
  g_config.host[sizeof(g_config.host) - 1] = '\0';
  g_prefs.putString("host", g_config.host);
}

void setPort(uint16_t port) {
  if (g_config.port == port) return;
  g_config.port = port;
  g_prefs.putUShort("port", port);
}

void setUseMiles(bool miles) {
  if (g_config.useMiles == miles) return;
  g_config.useMiles = miles;
  g_prefs.putBool("miles", miles);
}

void setPage(uint8_t page) {
  if (page > 2 || g_config.page == page) return;
  g_config.page = page;
  g_prefs.putUChar("page", page);
}

}  // namespace dashcfg
