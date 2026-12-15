#include "model/HolidayParser.h"

namespace holidays {

bool parse(const uint8_t* payload, size_t length, CountryHolidays& out) {
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, payload, length);
  if (err) {
    Serial.printf("[holidays] JSON invalido: %s\n", err.c_str());
    return false;
  }

  JsonObject root = doc.as<JsonObject>();
  if (root.isNull()) {
    Serial.println("[holidays] payload no es un objeto");
    return false;
  }

  JsonObject byYear = root["holidays"].as<JsonObject>();
  if (byYear.isNull()) {
    Serial.println("[holidays] falta el objeto 'holidays'");
    return false;
  }

  CountryHolidays parsed{};

  const char* label = root["label"] | "";
  strlcpy(parsed.label, label, kLabelLen);

  // "color" llega como string en los payloads reales ("58793"), pero se acepta
  // tambien como numero por si el productor cambia.
  JsonVariant color = root["color"];
  if (color.is<const char*>()) {
    parsed.color = static_cast<uint16_t>(strtoul(color.as<const char*>(), nullptr, 10));
  } else {
    parsed.color = color | uint16_t{0};
  }

  uint8_t yearCount = 0;
  uint16_t totalDays = 0;
  for (JsonPair entry : byYear) {
    if (yearCount >= kMaxYears) {
      Serial.printf("[holidays] mas de %u anos, se ignora '%s'\n", kMaxYears, entry.key().c_str());
      break;
    }
    uint32_t year = strtoul(entry.key().c_str(), nullptr, 10);
    if (year < 1970 || year > 2200) {
      Serial.printf("[holidays] ano fuera de rango: '%s'\n", entry.key().c_str());
      continue;
    }

    JsonArray months = entry.value().as<JsonArray>();
    if (months.isNull()) {
      Serial.printf("[holidays] el ano %lu no es un array de meses\n", year);
      continue;
    }

    YearMask& ym = parsed.years[yearCount];
    ym.year = static_cast<uint16_t>(year);

    uint8_t monthIndex = 0;
    for (JsonVariant monthDays : months) {
      if (monthIndex > 11) break;
      JsonArray days = monthDays.as<JsonArray>();
      if (!days.isNull()) {
        for (JsonVariant d : days) {
          int day = d | 0;
          if (day >= 1 && day <= 31) {
            ym.months[monthIndex] |= (1UL << (day - 1));
            ++totalDays;
          }
        }
      }
      ++monthIndex;
    }
    ++yearCount;
  }

  if (yearCount == 0) {
    Serial.println("[holidays] no se pudo leer ningun ano, se conserva lo anterior");
    return false;
  }

  parsed.yearCount = yearCount;
  parsed.valid = true;
  out = parsed;

  Serial.printf("[holidays] '%s' color=0x%04X anos=%u dias=%u\n", parsed.label,
                parsed.color, yearCount, totalDays);
  return true;
}

}  // namespace holidays
