#include "deck/IconCache.h"

#include <LittleFS.h>
#include <esp_heap_caps.h>

#include "core/Storage.h"

namespace icons {
namespace {

constexpr size_t kMaxEntries = 128;  // 1,6 MB de PSRAM como mucho

struct Entry {
  char name[24];
  uint16_t* pixels;  // nullptr = se busco y no habia (no se vuelve a buscar)
};

Entry g_entries[kMaxEntries];
size_t g_count = 0;

}  // namespace

const uint16_t* get(const char* name) {
  if (name == nullptr || name[0] == '\0' || !storage::ready()) return nullptr;
  for (size_t i = 0; i < g_count; ++i) {
    if (strcmp(g_entries[i].name, name) == 0) return g_entries[i].pixels;
  }
  if (g_count >= kMaxEntries) return nullptr;

  Entry& e = g_entries[g_count++];
  strlcpy(e.name, name, sizeof(e.name));
  e.pixels = nullptr;

  char path[48];
  snprintf(path, sizeof(path), "/icons/%s.bin", name);
  File f = LittleFS.open(path, "r");
  if (!f) {
    Serial.printf("[icons] %s no existe\n", path);
    return nullptr;
  }
  if (f.size() != kBytes) {
    Serial.printf("[icons] %s mide %u bytes (deben ser %u)\n", path, unsigned(f.size()),
                  unsigned(kBytes));
    f.close();
    return nullptr;
  }
  auto* buf = static_cast<uint16_t*>(heap_caps_malloc(kBytes, MALLOC_CAP_SPIRAM));
  if (buf != nullptr && f.read(reinterpret_cast<uint8_t*>(buf), kBytes) == kBytes) {
    e.pixels = buf;
  } else {
    free(buf);
  }
  f.close();
  return e.pixels;
}

void clear() {
  for (size_t i = 0; i < g_count; ++i) free(g_entries[i].pixels);
  g_count = 0;
}

}  // namespace icons
