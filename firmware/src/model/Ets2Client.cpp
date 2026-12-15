#include "model/Ets2Client.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <math.h>
#include <string.h>

#include "Defaults.h"
#include "model/BufferedStream.h"

namespace ets2 {
namespace {

WiFiClient g_client;
HTTPClient g_http;
JsonDocument g_doc;  // v7: el pool se reutiliza entre llamadas tras clear()

char g_url[96] = "";
bool g_useMiles = defaults::kUseMiles;
uint8_t g_failures = 0;
bool g_begun = false;

#ifdef PERF_LOG
uint32_t g_httpMs = 0;
uint32_t g_parseMs = 0;
#endif

void buildUrl(const char* host, uint16_t port) {
  snprintf(g_url, sizeof(g_url), "http://%s:%u%s", host, port, defaults::kTelemetryPath);
}

// Filtro de ArduinoJson: el JSON de Funbit ronda los 8 KB y en un ESP32 sin
// PSRAM no cabe entero. Con el filtro solo se materializan estos ~30 campos.
// API de la v7: los objetos anidados se crean solos al asignar.
const JsonDocument& filterDoc() {
  static JsonDocument f;
  if (f.isNull()) {
    f["game"]["connected"] = true;
    f["game"]["paused"] = true;
    f["game"]["time"] = true;

    JsonObject t = f["truck"].to<JsonObject>();
    t["make"] = true;
    t["model"] = true;
    t["electricOn"] = true;
    t["speed"] = true;
    t["cruiseControlOn"] = true;
    t["cruiseControlSpeed"] = true;
    t["engineRpm"] = true;
    t["engineRpmMax"] = true;
    t["displayedGear"] = true;
    t["fuel"] = true;
    t["fuelCapacity"] = true;
    t["fuelAverageConsumption"] = true;
    t["fuelWarningOn"] = true;
    t["airPressureWarningOn"] = true;
    t["airPressureEmergencyOn"] = true;
    // El INTERRUPTOR del intermitente, no la lampara: a 10 Hz no se puede
    // seguir el ciclo de ~1,5 Hz de blinkerLeftActive por muestreo, asi que el
    // parpadeo lo hace la interfaz.
    t["blinkerLeftOn"] = true;
    t["blinkerRightOn"] = true;
    t["lightsParkingOn"] = true;
    t["lightsBeamLowOn"] = true;
    t["lightsBeamHighOn"] = true;
    t["lightsBrakeOn"] = true;
    t["lightsBeaconOn"] = true;
    t["parkBrakeOn"] = true;

    JsonObject n = f["navigation"].to<JsonObject>();
    n["estimatedDistance"] = true;
    n["estimatedTime"] = true;
    n["speedLimit"] = true;
  }
  return f;
}

// Dias transcurridos desde el 1 de enero del ano 1 (algoritmo de dias civiles
// de Howard Hinnant). Exacto, sin dependencias y sin tocar struct tm.
int32_t daysFromCivil(int32_t y, uint32_t m, uint32_t d) {
  y -= m <= 2;
  const int32_t era = (y >= 0 ? y : y - 399) / 400;
  const uint32_t yoe = uint32_t(y - era * 400);
  const uint32_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const uint32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + int32_t(doe);
}

// Funbit codifica navigation.estimatedTime como una DURACION disfrazada de
// fecha desde el ano 1: "0001-01-05T05:11:00Z" son 4 dias, 5 h y 11 min.
//
// ETS2Board usa strptime + tm_yday para esto, pero la implementacion de newlib
// no garantiza rellenar tm_yday a partir de ano/mes/dia, con lo que las ETA de
// mas de 24 h pueden salir mal. Aqui se calcula a mano.
bool parseIso(const char* s, int& year, int& month, int& day, int& hh, int& mm, int& ss) {
  if (s == nullptr) return false;
  return sscanf(s, "%d-%d-%dT%d:%d:%d", &year, &month, &day, &hh, &mm, &ss) == 6;
}

uint16_t durationMinutes(const char* iso) {
  int y, mo, d, hh, mm, ss;
  if (!parseIso(iso, y, mo, d, hh, mm, ss)) return kNoValue;
  const int32_t days = daysFromCivil(y, mo, d) - daysFromCivil(1, 1, 1);
  if (days < 0) return kNoValue;
  const int32_t total = (days * 24 + hh) * 60 + mm + (ss >= 30 ? 1 : 0);
  return total > 0 ? uint16_t(min<int32_t>(total, kNoValue - 1)) : kNoValue;
}

uint16_t clockMinutes(const char* iso) {
  int y, mo, d, hh, mm, ss;
  if (!parseIso(iso, y, mo, d, hh, mm, ss)) return kNoValue;
  return uint16_t(hh * 60 + mm);
}

double toUnits(double km) { return g_useMiles ? km * 0.621371 : km; }

bool isEvModel(const char* model) {
  if (model == nullptr) return false;
  for (auto m = &defaults::kEvTrucks[0]; *m != nullptr; ++m) {
    if (strcmp(model, *m) == 0) return true;
  }
  return false;
}

// Deja el socket limpio antes de reutilizar la conexion. El parser se detiene
// en la llave final, asi que puede quedar cola (el \r\n de cierre, un salto de
// cortesia); con setReuse(true) esos bytes corromperian la respuesta siguiente.
void drain(BufferedStream& bs, int contentLength) {
  const uint32_t deadline = millis() + 50;
  if (contentLength > 0) {
    while (int(bs.consumed()) < contentLength && millis() < deadline) {
      if (bs.read() < 0) break;
    }
  }
  while (bs.available() > 0 && millis() < deadline) bs.read();
}

// Vuelca los campos del documento al estado. Solo se llama cuando el parseo ha
// ido bien: hasta ese momento no se toca `s`, para poder seguir mostrando el
// ultimo dato valido si el sondeo falla.
void apply(Ets2State& s, JsonDocument& doc) {
  JsonObject truck = doc["truck"];
  if (!truck.isNull()) {
    const char* make = truck["make"] | "";
    const char* model = truck["model"] | "";
    if (*make || *model) {
      snprintf(s.truck, sizeof(s.truck), "%s%s%s", make, (*make && *model) ? " " : "", model);
    }
    s.isEV = isEvModel(model);
    s.electricOn = truck["electricOn"] | false;

    s.speed = uint16_t(lround(fabs(toUnits(truck["speed"] | 0.0))));
    s.cruise = (truck["cruiseControlOn"] | false)
                   ? uint16_t(lround(toUnits(truck["cruiseControlSpeed"] | 0.0)))
                   : 0;

    s.rpm = uint16_t(lround(truck["engineRpm"] | 0.0));
    const uint16_t rpmMax = uint16_t(lround(truck["engineRpmMax"] | 0.0));
    if (rpmMax > 0) s.rpmMax = rpmMax;  // si no llega, se conserva el anterior
    s.gear = int8_t(constrain(truck["displayedGear"] | 0, -9, 24));

    // Si el juego no da capacidad todavia se usa el mayor deposito de la flota
    // base, para no dividir por cero ni pintar un 100 % falso.
    double tank = truck["fuelCapacity"] | 0.0;
    if (tank <= 0.0) tank = defaults::kDefaultTankLitres;
    const double fuel = truck["fuel"] | 0.0;
    s.fuelPct = uint8_t(constrain(lround(fuel * 100.0 / tank), 0L, 100L));
    s.fuelWarn = truck["fuelWarningOn"] | false;

    const double avg = truck["fuelAverageConsumption"] | 0.0;
    if (avg > 0.0) {
      // El consumo medio tarda kilometros en estabilizarse; hasta entonces se
      // conserva el valor anterior en vez de pintar una autonomia absurda.
      s.fuelRange = uint16_t(constrain(lround(toUnits(fuel / avg)), 0L, 9999L));
    }

    s.airWarn = truck["airPressureWarningOn"] | false;
    s.airEmerg = truck["airPressureEmergencyOn"] | false;
    s.blinkLeft = truck["blinkerLeftOn"] | false;
    s.blinkRight = truck["blinkerRightOn"] | false;
    s.parkingLight = truck["lightsParkingOn"] | false;
    s.lowBeam = truck["lightsBeamLowOn"] | false;
    s.highBeam = truck["lightsBeamHighOn"] | false;
    s.brakeLights = truck["lightsBrakeOn"] | false;
    s.beacon = truck["lightsBeaconOn"] | false;
    s.parkBrake = truck["parkBrakeOn"] | false;
  }

  JsonObject nav = doc["navigation"];
  if (!nav.isNull()) {
    s.etaDist = uint16_t(constrain(lround(toUnits((nav["estimatedDistance"] | 0.0) / 1000.0)),
                                   0L, 9999L));
    s.etaMin = durationMinutes(nav["estimatedTime"]);
    s.limit = uint16_t(lround(toUnits(nav["speedLimit"] | 0.0)));
  }

  s.gameTimeMin = clockMinutes(doc["game"]["time"]);
  s.stamp = millis();
}

}  // namespace

void begin(const char* host, uint16_t port, bool useMiles) {
  buildUrl(host, port);
  g_useMiles = useMiles;
  g_http.setReuse(true);
  g_begun = true;
  Serial.printf("[ets2] endpoint %s\n", g_url);
}

void setEndpoint(const char* host, uint16_t port) {
  buildUrl(host, port);
  Serial.printf("[ets2] endpoint %s\n", g_url);
}

void setUseMiles(bool miles) { g_useMiles = miles; }

LinkState poll(Ets2State& state) {
  if (!g_begun) return LinkState::Boot;
  if (WiFi.status() != WL_CONNECTED) {
    g_failures = 0;  // el backoff del servidor no aplica si el problema es la red
    return LinkState::NoWifi;
  }

#ifdef PERF_LOG
  const uint32_t t0 = millis();
#endif

  if (!g_http.begin(g_client, g_url)) {
    ++g_failures;
    return LinkState::ServerDown;
  }
  g_http.setConnectTimeout(defaults::kHttpConnectTimeoutMs);
  g_http.setTimeout(defaults::kHttpReadTimeoutMs);

  const int code = g_http.GET();
  if (code != HTTP_CODE_OK) {
    // Solo se registra el primer fallo de una racha: si no, un servidor caido
    // llena el log a 10 lineas por segundo.
    if (g_failures == 0) Serial.printf("[ets2] respuesta invalida: %d\n", code);
    ++g_failures;
    g_http.end();
    g_client.stop();  // conexion en estado desconocido: forzar una nueva
    return LinkState::ServerDown;
  }

  const int len = g_http.getSize();
  if (len < 0 && g_failures == 0) {
    Serial.println("[ets2] AVISO: respuesta sin Content-Length (chunked)");
  }

#ifdef PERF_LOG
  const uint32_t t1 = millis();
#endif

  BufferedStream bs(g_http.getStream());
  g_doc.clear();
  const DeserializationError err =
      deserializeJson(g_doc, bs, DeserializationOption::Filter(filterDoc()));

  if (err) {
    Serial.printf("[ets2] parseo fallido: %s\n", err.c_str());
    ++g_failures;
    g_http.end();
    g_client.stop();
    return LinkState::ServerDown;
  }

  drain(bs, len);
  g_http.end();
  g_failures = 0;

#ifdef PERF_LOG
  g_httpMs = t1 - t0;
  g_parseMs = millis() - t1;
#endif

  JsonObject game = g_doc["game"];
  if (game.isNull() || !(game["connected"] | false)) return LinkState::GameOff;
  if (game["paused"] | false) return LinkState::Paused;

  apply(state, g_doc);
  return LinkState::Driving;
}

uint32_t nextDelayMs(LinkState link) {
  switch (link) {
    case LinkState::Driving:
      return defaults::kPollDrivingMs;
    case LinkState::Paused:
    case LinkState::GameOff:
      return defaults::kPollPausedMs;
    case LinkState::NoWifi:
      return defaults::kPollDownMs;
    default:
      // Backoff: tras una racha de fallos no tiene sentido machacar el socket.
      return g_failures >= defaults::kMaxFailures ? defaults::kPollDownMaxMs
                                                  : defaults::kPollDownMs;
  }
}

#ifdef PERF_LOG
uint32_t lastHttpMs() { return g_httpMs; }
uint32_t lastParseMs() { return g_parseMs; }
#endif

}  // namespace ets2
