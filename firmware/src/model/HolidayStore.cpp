#include "model/HolidayStore.h"

#include <Preferences.h>

namespace holidays {
namespace {

CountryHolidays g_data[kCountries] = {};

constexpr const char* kNamespace = "mdesk";
constexpr const char* kKey = "holidays";

// Version del formato en NVS. Si algun dia cambia el layout del struct, subirla
// invalida lo guardado en vez de leer basura.
constexpr uint32_t kBlobVersion = 1;

struct Blob {
  uint32_t version;
  CountryHolidays countries[kCountries];
};

}  // namespace

bool isHoliday(uint8_t country, uint16_t year, uint8_t month, uint8_t day) {
  if (country >= kCountries || month > 11 || day < 1 || day > 31) return false;
  const CountryHolidays& c = g_data[country];
  if (!c.valid) return false;
  for (uint8_t i = 0; i < c.yearCount; ++i) {
    if (c.years[i].year == year) {
      return (c.years[i].months[month] & (1UL << (day - 1))) != 0;
    }
  }
  return false;  // ano fuera de los datos recibidos
}

const CountryHolidays& country(uint8_t index) {
  static const CountryHolidays kEmpty = {};
  return index < kCountries ? g_data[index] : kEmpty;
}

bool hasData(uint8_t index) { return index < kCountries && g_data[index].valid; }

bool set(uint8_t index, const CountryHolidays& data) {
  if (index >= kCountries) return false;
  if (memcmp(&g_data[index], &data, sizeof(CountryHolidays)) == 0) return false;
  g_data[index] = data;
  return true;
}

void load() {
  Preferences prefs;
  if (!prefs.begin(kNamespace, /*readOnly=*/true)) return;

  Blob blob{};
  size_t read = prefs.getBytes(kKey, &blob, sizeof(blob));
  prefs.end();

  if (read != sizeof(blob) || blob.version != kBlobVersion) {
    if (read != 0) {
      Serial.printf("[holidays] NVS descartado (%u B, version %u)\n", read, blob.version);
    }
    return;
  }

  uint8_t restored = 0;
  for (uint8_t i = 0; i < kCountries; ++i) {
    g_data[i] = blob.countries[i];
    g_data[i].label[kLabelLen - 1] = '\0';  // por si el blob venia corrupto
    if (g_data[i].valid) ++restored;
  }
  Serial.printf("[holidays] %u paises restaurados desde NVS\n", restored);
}

void save() {
  Blob blob{};
  blob.version = kBlobVersion;
  for (uint8_t i = 0; i < kCountries; ++i) blob.countries[i] = g_data[i];

  Preferences prefs;
  if (!prefs.begin(kNamespace, /*readOnly=*/false)) {
    Serial.println("[holidays] no se pudo abrir NVS para guardar");
    return;
  }
  size_t written = prefs.putBytes(kKey, &blob, sizeof(blob));
  prefs.end();
  if (written != sizeof(blob)) {
    Serial.printf("[holidays] guardado incompleto: %u de %u B\n", written, sizeof(blob));
  }
}

}  // namespace holidays
