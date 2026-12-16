#include "core/Storage.h"

#include <LittleFS.h>

namespace storage {
namespace {
bool g_ready = false;
}

bool begin() {
  // formatOnFail = true: la primera vez la particion esta en blanco.
  g_ready = LittleFS.begin(true, "/littlefs", 10, "littlefs");
  if (!g_ready) {
    Serial.println("[fs] LittleFS no se pudo montar");
    return false;
  }
  if (!LittleFS.exists("/icons")) LittleFS.mkdir("/icons");
  Serial.printf("[fs] LittleFS %u KB usados de %u KB\n", usedBytes() / 1024, totalBytes() / 1024);
  return true;
}

bool ready() { return g_ready; }

uint32_t totalBytes() { return g_ready ? uint32_t(LittleFS.totalBytes()) : 0; }
uint32_t usedBytes() { return g_ready ? uint32_t(LittleFS.usedBytes()) : 0; }

bool isWritablePath(const char* path) {
  if (strcmp(path, "/deck.json") == 0) return true;
  static constexpr const char* kPrefix = "/icons/";
  static constexpr const char* kSuffix = ".bin";
  const size_t len = strlen(path), pre = strlen(kPrefix), suf = strlen(kSuffix);
  if (len <= pre + suf || strncmp(path, kPrefix, pre) != 0) return false;
  if (strcmp(path + len - suf, kSuffix) != 0) return false;
  const size_t nameLen = len - pre - suf;
  if (nameLen > 20) return false;
  for (size_t i = pre; i < len - suf; ++i) {
    const char c = path[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
  }
  return true;
}

}  // namespace storage
