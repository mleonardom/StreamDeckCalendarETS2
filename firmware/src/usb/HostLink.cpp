#include "usb/HostLink.h"

#if !ARDUINO_USB_MODE

#include <LittleFS.h>
#include <USBHIDVendor.h>

#include "Defaults.h"
#include "Layout.h"
#include "core/Storage.h"
#include "deck/IconCache.h"

namespace hostlink {
namespace {

// Global: registra su interfaz en el constructor, antes de que el core
// arranque el USB (ver usb/UsbHid.h).
USBHIDVendor g_vendor(63, false);

constexpr size_t kFrame = 63;
constexpr size_t kPayload = 60;
constexpr uint8_t kProtoVersion = 1;
constexpr uint32_t kAppTimeoutMs = 5000;
constexpr uint8_t kFramesPerPoll = 16;

// Ordenes de la app.
enum : uint8_t {
  kHello = 0x01,
  kFileBegin = 0x10,
  kFileData = 0x11,
  kFileEnd = 0x12,
  kFileDelete = 0x13,
  kFileList = 0x14,
  kFileRead = 0x15,
  kReload = 0x20,
};

// Respuestas y avisos de la placa.
enum : uint8_t {
  kAck = 0x80,
  kHelloReply = 0x81,
  kListEntry = 0x94,
  kReadData = 0x95,
  kEventKey = 0xA0,
  kEventEncoder = 0xA1,
};

enum Status : uint8_t {
  kOk = 0,
  kBadRequest = 1,
  kBadPath = 2,
  kIoError = 3,
  kCrcMismatch = 4,
  kNoStorage = 5,
  kBadConfig = 6,
  kUnknownCommand = 7,
  kOutOfOrder = 8,
};

uint32_t g_lastRx = 0;
bool g_everRx = false;
bool g_reloadPending = false;

// Subida en curso.
File g_up;
char g_upPath[48] = {};
uint32_t g_upSize = 0, g_upCrc = 0, g_upDone = 0, g_upRunning = 0;

// ---------------------------------------------------------------------------

uint32_t crcUpdate(uint32_t crc, const uint8_t* p, size_t n) {
  // CRC-32 IEEE (el de zlib.crc32), bit a bit: los archivos son pequenos.
  crc = ~crc;
  while (n--) {
    crc ^= *p++;
    for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

uint32_t rd32(const uint8_t* p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

void wr32(uint8_t* p, uint32_t v) {
  p[0] = uint8_t(v);
  p[1] = uint8_t(v >> 8);
  p[2] = uint8_t(v >> 16);
  p[3] = uint8_t(v >> 24);
}

void send(uint8_t cmd, uint8_t seq, const uint8_t* data, size_t len) {
  uint8_t f[kFrame] = {};
  if (len > kPayload) len = kPayload;
  f[0] = cmd;
  f[1] = seq;
  f[2] = uint8_t(len);
  if (len > 0) memcpy(f + 3, data, len);
  g_vendor.write(f, kFrame);
}

void ack(uint8_t cmd, uint8_t seq, Status st, const char* msg = nullptr, const uint8_t* extra = nullptr,
         size_t extraLen = 0) {
  uint8_t p[kPayload] = {};
  p[0] = cmd;
  p[1] = st;
  size_t n = 2;
  if (extra != nullptr) {
    memcpy(p + n, extra, extraLen);
    n += extraLen;
  }
  if (msg != nullptr) {
    const size_t m = strnlen(msg, kPayload - n);
    memcpy(p + n, msg, m);
    n += m;
  }
  send(kAck, seq, p, n);
  if (st != kOk) Serial.printf("[host] orden 0x%02X -> error %u %s\n", cmd, st, msg ? msg : "");
}

// Copia una ruta terminada en cero, acotada a lo que trae la trama.
void takePath(const uint8_t* p, size_t avail, char* out, size_t outLen) {
  const size_t n = strnlen(reinterpret_cast<const char*>(p), avail < outLen - 1 ? avail : outLen - 1);
  memcpy(out, p, n);
  out[n] = '\0';
}

void abortUpload() {
  if (g_up) {
    g_up.close();
    char tmp[56];
    snprintf(tmp, sizeof(tmp), "%s.tmp", g_upPath);
    LittleFS.remove(tmp);
  }
  g_upPath[0] = '\0';
}

// ---------------------------------------------------------------------------

void onHello(uint8_t seq) {
  uint8_t p[kPayload] = {};
  p[0] = kProtoVersion;
  p[1] = layout::deck::kCols;
  p[2] = layout::deck::kRows;
  p[3] = uint8_t(icons::kSize);
  p[4] = deck::pageCount();
  p[5] = deck::fromFile() ? 1 : 0;
  wr32(p + 6, storage::totalBytes());
  wr32(p + 10, storage::usedBytes());
  strlcpy(reinterpret_cast<char*>(p + 14), defaults::kDeviceName, kPayload - 14);
  send(kHelloReply, seq, p, 14 + strlen(defaults::kDeviceName) + 1);
}

void onFileBegin(uint8_t seq, const uint8_t* d, size_t len) {
  if (!storage::ready()) return ack(kFileBegin, seq, kNoStorage);
  if (len < 9) return ack(kFileBegin, seq, kBadRequest);
  abortUpload();
  char path[48];
  takePath(d + 8, len - 8, path, sizeof(path));
  if (!storage::isWritablePath(path)) return ack(kFileBegin, seq, kBadPath, path);

  g_upSize = rd32(d);
  g_upCrc = rd32(d + 4);
  if (g_upSize > 512 * 1024) return ack(kFileBegin, seq, kBadRequest, "demasiado grande");

  char tmp[56];
  snprintf(tmp, sizeof(tmp), "%s.tmp", path);
  g_up = LittleFS.open(tmp, "w");
  if (!g_up) return ack(kFileBegin, seq, kIoError, tmp);
  strlcpy(g_upPath, path, sizeof(g_upPath));
  g_upDone = 0;
  g_upRunning = 0;
  ack(kFileBegin, seq, kOk);
}

void onFileData(uint8_t seq, const uint8_t* d, size_t len) {
  if (!g_up) return ack(kFileData, seq, kBadRequest, "sin subida en curso");
  if (len < 4) return ack(kFileData, seq, kBadRequest);
  const uint32_t offset = rd32(d);
  const size_t n = len - 4;
  if (offset != g_upDone || g_upDone + n > g_upSize) {
    abortUpload();
    return ack(kFileData, seq, kOutOfOrder);
  }
  if (g_up.write(d + 4, n) != n) {
    abortUpload();
    return ack(kFileData, seq, kIoError);
  }
  g_upRunning = crcUpdate(g_upRunning, d + 4, n);
  g_upDone += n;
  ack(kFileData, seq, kOk);
}

void onFileEnd(uint8_t seq) {
  if (!g_up) return ack(kFileEnd, seq, kBadRequest, "sin subida en curso");
  g_up.close();
  char tmp[56];
  snprintf(tmp, sizeof(tmp), "%s.tmp", g_upPath);
  if (g_upDone != g_upSize || g_upRunning != g_upCrc) {
    LittleFS.remove(tmp);
    g_upPath[0] = '\0';
    return ack(kFileEnd, seq, kCrcMismatch);
  }
  // Solo ahora se sustituye el archivo: una subida cortada no estropea nada.
  if (LittleFS.exists(g_upPath)) LittleFS.remove(g_upPath);
  const bool ok = LittleFS.rename(tmp, g_upPath);
  Serial.printf("[host] %s: %u bytes %s\n", g_upPath, g_upSize, ok ? "ok" : "FALLO al renombrar");
  g_upPath[0] = '\0';
  ack(kFileEnd, seq, ok ? kOk : kIoError);
}

void onFileDelete(uint8_t seq, const uint8_t* d, size_t len) {
  if (!storage::ready()) return ack(kFileDelete, seq, kNoStorage);
  char path[48];
  takePath(d, len, path, sizeof(path));
  if (!storage::isWritablePath(path)) return ack(kFileDelete, seq, kBadPath, path);
  const bool existed = LittleFS.exists(path);
  if (existed) LittleFS.remove(path);
  Serial.printf("[host] borrado %s%s\n", path, existed ? "" : " (no existia)");
  ack(kFileDelete, seq, kOk);
}

void onFileList(uint8_t seq, const uint8_t* d, size_t len) {
  if (!storage::ready()) return ack(kFileList, seq, kNoStorage);
  char dir[48];
  takePath(d, len, dir, sizeof(dir));
  if (dir[0] == '\0') strlcpy(dir, "/", sizeof(dir));
  File root = LittleFS.open(dir);
  if (!root || !root.isDirectory()) return ack(kFileList, seq, kBadPath, dir);
  uint32_t n = 0;
  for (File f = root.openNextFile(); f; f = root.openNextFile()) {
    uint8_t p[kPayload] = {};
    wr32(p, f.isDirectory() ? 0xFFFFFFFFu : uint32_t(f.size()));
    strlcpy(reinterpret_cast<char*>(p + 4), f.name(), kPayload - 4);
    send(kListEntry, seq, p, 4 + strlen(reinterpret_cast<char*>(p + 4)) + 1);
    ++n;
  }
  uint8_t extra[4];
  wr32(extra, n);
  ack(kFileList, seq, kOk, nullptr, extra, 4);
}

void onFileRead(uint8_t seq, const uint8_t* d, size_t len) {
  if (!storage::ready()) return ack(kFileRead, seq, kNoStorage);
  char path[48];
  takePath(d, len, path, sizeof(path));
  // Leer si se deja cualquier cosa del sistema de archivos (es de la app).
  File f = LittleFS.open(path, "r");
  if (!f || f.isDirectory()) return ack(kFileRead, seq, kBadPath, path);
  uint32_t offset = 0, crc = 0;
  uint8_t p[kPayload];
  for (;;) {
    const size_t n = f.read(p + 4, kPayload - 4);
    if (n == 0) break;
    wr32(p, offset);
    send(kReadData, seq, p, 4 + n);
    crc = crcUpdate(crc, p + 4, n);
    offset += n;
  }
  f.close();
  uint8_t extra[8];
  wr32(extra, offset);
  wr32(extra + 4, crc);
  ack(kFileRead, seq, kOk, nullptr, extra, 8);
}

void onReload(uint8_t seq) {
  icons::clear();
  char why[56] = "";
  const bool ok = deck::load(why, sizeof(why));
  g_reloadPending = true;
  ack(kReload, seq, ok ? kOk : kBadConfig, ok ? nullptr : why);
}

void handle(const uint8_t* f) {
  const uint8_t cmd = f[0], seq = f[1];
  size_t len = f[2];
  if (len > kPayload) len = kPayload;
  const uint8_t* d = f + 3;
  switch (cmd) {
    case kHello: onHello(seq); break;
    case kFileBegin: onFileBegin(seq, d, len); break;
    case kFileData: onFileData(seq, d, len); break;
    case kFileEnd: onFileEnd(seq); break;
    case kFileDelete: onFileDelete(seq, d, len); break;
    case kFileList: onFileList(seq, d, len); break;
    case kFileRead: onFileRead(seq, d, len); break;
    case kReload: onReload(seq); break;
    default: ack(cmd, seq, kUnknownCommand); break;
  }
}

}  // namespace

void begin() {
  g_vendor.begin();
  g_vendor.setRxBufferSize(2048);  // begin() lo deja en 256
}

void poll() {
  uint8_t f[kFrame];
  for (uint8_t i = 0; i < kFramesPerPoll && g_vendor.available() >= int(kFrame); ++i) {
    if (g_vendor.read(f, kFrame) != kFrame) break;
    if (!g_everRx) Serial.println("[host] la app se ha conectado");
    g_everRx = true;
    g_lastRx = millis();
    handle(f);
  }
}

bool appConnected() { return g_everRx && millis() - g_lastRx < kAppTimeoutMs; }

bool takeReload() {
  const bool r = g_reloadPending;
  g_reloadPending = false;
  return r;
}

void sendKeyEvent(uint8_t page, uint8_t key, deck::ActionType type, bool longPress) {
  if (!appConnected()) return;
  const uint8_t p[4] = {page, key, uint8_t(type), uint8_t(longPress ? 1 : 0)};
  send(kEventKey, 0, p, sizeof(p));
}

void sendEncoderEvent(uint8_t page, uint8_t encoder, uint8_t input, deck::ActionType type) {
  if (!appConnected()) return;
  const uint8_t p[4] = {page, encoder, input, uint8_t(type)};
  send(kEventEncoder, 0, p, sizeof(p));
}

}  // namespace hostlink

#else  // sd-diag: USB-Serial-JTAG, sin HID.

namespace hostlink {
void begin() {}
void poll() {}
bool appConnected() { return false; }
bool takeReload() { return false; }
void sendKeyEvent(uint8_t, uint8_t, deck::ActionType, bool) {}
void sendEncoderEvent(uint8_t, uint8_t, uint8_t, deck::ActionType) {}
}  // namespace hostlink

#endif
