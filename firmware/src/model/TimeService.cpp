#include "model/TimeService.h"

namespace timeservice {
namespace {

struct tm g_now = {};
time_t g_lastEpoch = 0;

bool g_valid = false;
bool g_second = false;
bool g_minute = false;
bool g_hour = false;
bool g_day = false;

// Cualquier epoch anterior a 2021 significa que el RTC arranco sin sincronizar.
constexpr time_t kPlausibleEpoch = 1609459200;  // 2021-01-01

}  // namespace

void begin() {
  configTzTime(kTimezone, kNtpServer);
  // No se espera aqui: la pantalla arranca ya y el reloj se rellena cuando
  // llegue la hora. El firmware anterior bloqueaba el arranque en esto.
}

bool update() {
  time_t epoch = time(nullptr);

  g_second = g_minute = g_hour = g_day = false;

  if (epoch == g_lastEpoch) return false;

  const int prevMin = g_now.tm_min;
  const int prevHour = g_now.tm_hour;
  const int prevDay = g_now.tm_mday;
  const bool wasValid = g_valid;

  g_lastEpoch = epoch;
  localtime_r(&epoch, &g_now);  // el unico localtime, con el de peek()

  g_valid = epoch >= kPlausibleEpoch;
  if (!g_valid) return false;

  g_second = true;
  // Al pasar de "sin hora" a "con hora" todo cuenta como cambiado, para que la
  // pantalla se rellene entera de golpe.
  g_minute = !wasValid || g_now.tm_min != prevMin;
  g_hour = !wasValid || g_now.tm_hour != prevHour;
  g_day = !wasValid || g_now.tm_mday != prevDay;
  return true;
}

bool secondChanged() { return g_second; }
bool minuteChanged() { return g_minute; }
bool hourChanged() { return g_hour; }
bool dayChanged() { return g_day; }
bool isValid() { return g_valid; }
const struct tm& now() { return g_now; }

bool peek(struct tm* out) {
  static time_t last = 0;
  static struct tm cached = {};
  const time_t epoch = time(nullptr);
  if (epoch < kPlausibleEpoch) return false;
  if (epoch != last) {  // se llama en cada vuelta del bucle: convertir 1 vez/s
    last = epoch;
    localtime_r(&epoch, &cached);
  }
  *out = cached;
  return true;
}

}  // namespace timeservice
