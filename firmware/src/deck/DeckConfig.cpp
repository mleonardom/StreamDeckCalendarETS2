#include "deck/DeckConfig.h"

#include <ArduinoJson.h>
#include <LittleFS.h>
#include <esp_heap_caps.h>

#include "deck/DeckDefault.h"
#include "usb/UsbHid.h"

namespace deck {
namespace {

constexpr const char* kPath = "/deck.json";

// Dos juegos de paginas: se parsea en el inactivo y solo si sale bien se
// cambia de juego. Un JSON roto nunca deja la Deck a medias.
Page* g_sets[2] = {nullptr, nullptr};
uint8_t g_active = 0;
uint8_t g_count = 0;
bool g_fromFile = false;
Page g_emptyPage;  // por si se pide una pagina con la Deck sin cargar

// ---------------------------------------------------------------------------
// Nombres de teclas
// ---------------------------------------------------------------------------

struct Named {
  const char* name;
  uint16_t code;
};

// Teclas por nombre (codigo de uso HID, tabla 0x07). Letras, digitos y F1-F24
// se resuelven aparte.
constexpr Named kKeys[] = {
    {"enter", 0x28},  {"esc", 0x29},       {"escape", 0x29},  {"backspace", 0x2A},
    {"tab", 0x2B},    {"space", 0x2C},     {"minus", 0x2D},   {"equal", 0x2E},
    {"prtsc", 0x46},  {"printscreen", 0x46}, {"scrolllock", 0x47}, {"pause", 0x48},
    {"insert", 0x49}, {"ins", 0x49},       {"home", 0x4A},    {"pgup", 0x4B},
    {"delete", 0x4C}, {"del", 0x4C},       {"end", 0x4D},     {"pgdn", 0x4E},
    {"right", 0x4F},  {"left", 0x50},      {"down", 0x51},    {"up", 0x52},
    {"capslock", 0x39}, {"menu", 0x65},   {"period", 0x37},  {"comma", 0x36},
    {"plus", 0x2E},   {"slash", 0x38},
};

constexpr Named kMods[] = {
    {"ctrl", usbhid::kCtrl}, {"control", usbhid::kCtrl}, {"shift", usbhid::kShift},
    {"mayus", usbhid::kShift}, {"alt", usbhid::kAlt},    {"win", usbhid::kWin},
    {"gui", usbhid::kWin},   {"meta", usbhid::kWin},
};

constexpr Named kMedia[] = {
    {"playpause", usbhid::media::PlayPause}, {"next", usbhid::media::Next},
    {"prev", usbhid::media::Previous},       {"previous", usbhid::media::Previous},
    {"stop", 0x00B7},                        {"mute", usbhid::media::Mute},
    {"volup", usbhid::media::VolumeUp},      {"voldown", usbhid::media::VolumeDown},
    {"calculator", usbhid::media::Calculator}, {"browser", 0x0196},
    {"mail", 0x018A},                        {"mycomputer", 0x0194},
};

template <size_t N>
bool lookup(const Named (&table)[N], const char* name, uint16_t* out) {
  for (const Named& n : table) {
    if (strcasecmp(n.name, name) == 0) {
      *out = n.code;
      return true;
    }
  }
  return false;
}

// Una tecla suelta: "d", "7", "f13", "esc", "0x2C".
bool parseKey(const char* s, uint16_t* out) {
  const size_t len = strlen(s);
  if (len == 1) {
    const char c = char(tolower(s[0]));
    if (c >= 'a' && c <= 'z') return (*out = uint16_t(0x04 + (c - 'a'))), true;
    if (c >= '1' && c <= '9') return (*out = uint16_t(0x1E + (c - '1'))), true;
    if (c == '0') return (*out = 0x27), true;
    // Signos, por POSICION en el teclado US (en el espanol la tecla fisica es
    // la misma para . , - pero el resto cambia de simbolo).
    static constexpr char kPunct[] = "-=[]\\;'`,./";
    static constexpr uint8_t kPunctCode[] = {0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x33,
                                             0x34, 0x35, 0x36, 0x37, 0x38};
    for (size_t i = 0; i < sizeof(kPunctCode); ++i) {
      if (c == kPunct[i]) return (*out = kPunctCode[i]), true;
    }
  }
  if ((s[0] == 'f' || s[0] == 'F') && len <= 3) {
    const int n = atoi(s + 1);
    if (n >= 1 && n <= 12) return (*out = uint16_t(0x3A + n - 1)), true;
    if (n >= 13 && n <= 24) return (*out = uint16_t(0x68 + n - 13)), true;
  }
  if (len > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
    *out = uint16_t(strtoul(s, nullptr, 16));
    return *out != 0 && *out < 0xE0;
  }
  return lookup(kKeys, s, out);
}

// "ctrl+shift+esc" -> modificadores + tecla. Vale solo modificadores ("win").
bool parseHotkey(const char* text, uint8_t* mods, uint16_t* key) {
  *mods = 0;
  *key = 0;
  char buf[48];
  strlcpy(buf, text, sizeof(buf));
  char* save = nullptr;
  for (char* tok = strtok_r(buf, "+", &save); tok != nullptr; tok = strtok_r(nullptr, "+", &save)) {
    while (*tok == ' ') ++tok;
    uint16_t m;
    if (lookup(kMods, tok, &m)) {
      *mods |= uint8_t(m);
    } else if (*key == 0 && parseKey(tok, key)) {
      // ok
    } else {
      return false;
    }
  }
  return *mods != 0 || *key != 0;
}

uint16_t parseColor(const char* s, uint16_t fallback) {
  if (s == nullptr || s[0] != '#' || strlen(s) != 7) return fallback;
  const uint32_t rgb = strtoul(s + 1, nullptr, 16);
  const uint8_t r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
  return uint16_t(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// ---------------------------------------------------------------------------
// Acciones
// ---------------------------------------------------------------------------

// Devuelve false con el motivo si la accion no se entiende. Una accion vacia
// o ausente es None (valido).
bool parseAction(JsonVariantConst v, Action* a, char* why, size_t whyLen) {
  *a = Action{};
  if (v.isNull()) return true;
  const char* type = v["type"] | "";
  if (type[0] == '\0' || strcmp(type, "none") == 0) return true;

  if (strcmp(type, "hotkey") == 0) {
    const char* keys = v["keys"] | "";
    a->type = ActionType::Hotkey;
    if (!parseHotkey(keys, &a->mods, &a->code)) {
      snprintf(why, whyLen, "hotkey '%s' no valido", keys);
      return false;
    }
    strlcpy(a->arg, keys, sizeof(a->arg));
  } else if (strcmp(type, "media") == 0) {
    const char* key = v["key"] | "";
    a->type = ActionType::Media;
    if (!lookup(kMedia, key, &a->code)) {
      snprintf(why, whyLen, "media '%s' no valido", key);
      return false;
    }
  } else if (strcmp(type, "page") == 0) {
    a->type = ActionType::Page;
    JsonVariantConst p = v["page"];
    if (p.is<int>()) {
      a->code = uint16_t(p.as<int>());
    } else {
      const char* s = p | "";
      if (strcmp(s, "next") == 0) a->code = kPageNext;
      else if (strcmp(s, "prev") == 0) a->code = kPagePrev;
      else if (strcmp(s, "home") == 0) a->code = kPageHome;
      else {
        snprintf(why, whyLen, "page '%s' no valido", s);
        return false;
      }
    }
  } else if (strcmp(type, "mqtt") == 0) {
    a->type = ActionType::Mqtt;
    strlcpy(a->arg, v["payload"] | "", sizeof(a->arg));
  } else if (strcmp(type, "launch") == 0) {
    a->type = ActionType::Launch;
    strlcpy(a->arg, v["path"] | "", sizeof(a->arg));
  } else if (strcmp(type, "text") == 0) {
    a->type = ActionType::Text;
    strlcpy(a->arg, v["text"] | "", sizeof(a->arg));
  } else {
    snprintf(why, whyLen, "tipo de accion '%s' desconocido", type);
    return false;
  }
  return true;
}

// Encoders por defecto de una pagina que no los define: el 1 es el volumen
// del PC y el 2 pasa paginas.
void defaultEncoders(Page& p) {
  Action* e0 = p.encoders[0];
  e0[0] = {ActionType::Media, 0, usbhid::media::VolumeDown, {}};
  e0[1] = {ActionType::Media, 0, usbhid::media::VolumeUp, {}};
  e0[2] = {ActionType::Media, 0, usbhid::media::Mute, {}};
  Action* e1 = p.encoders[1];
  e1[0] = {ActionType::Page, 0, kPagePrev, {}};
  e1[1] = {ActionType::Page, 0, kPageNext, {}};
  e1[2] = {ActionType::Page, 0, kPageHome, {}};
}

bool parse(JsonDocument& doc, Page* pages, uint8_t* count, char* why, size_t whyLen) {
  JsonArrayConst arr = doc["pages"];
  if (arr.isNull() || arr.size() == 0) {
    snprintf(why, whyLen, "falta la lista 'pages'");
    return false;
  }
  if (arr.size() > kMaxPages) {
    snprintf(why, whyLen, "%u paginas (maximo %u)", unsigned(arr.size()), kMaxPages);
    return false;
  }

  uint8_t n = 0;
  for (JsonObjectConst jp : arr) {
    Page& p = pages[n];
    p = Page{};
    strlcpy(p.name, jp["name"] | "", sizeof(p.name));

    JsonArrayConst keys = jp["keys"];
    if (keys.size() > layout::deck::kCount) {
      snprintf(why, whyLen, "pagina %u: %u teclas (maximo %u)", n + 1, unsigned(keys.size()),
               layout::deck::kCount);
      return false;
    }
    uint8_t k = 0;
    for (JsonVariantConst jk : keys) {
      Key& key = p.keys[k];
      if (!jk.isNull()) {
        strlcpy(key.label, jk["label"] | "", sizeof(key.label));
        strlcpy(key.hint, jk["hint"] | "", sizeof(key.hint));
        strlcpy(key.icon, jk["icon"] | "", sizeof(key.icon));
        key.color = parseColor(jk["color"] | "", 0x5B2E);
        char sub[64];
        if (!parseAction(jk["action"], &key.action, sub, sizeof(sub))) {
          snprintf(why, whyLen, "pagina %u tecla %u: %s", n + 1, k + 1, sub);
          return false;
        }
        // Una tecla con rotulo o icono pero sin accion se dibuja igual (p. ej.
        // un titulo); sin nada de nada, es un hueco.
      }
      ++k;
    }

    defaultEncoders(p);
    JsonArrayConst encs = jp["encoders"];
    uint8_t e = 0;
    for (JsonObjectConst je : encs) {
      if (e >= kEncoders) break;
      const char* inputs[] = {"left", "right", "press"};
      for (uint8_t i = 0; i < uint8_t(EncInput::Count); ++i) {
        if (!je.containsKey(inputs[i])) continue;  // lo no definido se queda por defecto
        char sub[64];
        if (!parseAction(je[inputs[i]], &p.encoders[e][i], sub, sizeof(sub))) {
          snprintf(why, whyLen, "pagina %u encoder %u (%s): %s", n + 1, e + 1, inputs[i], sub);
          return false;
        }
      }
      ++e;
    }
    ++n;
  }
  *count = n;
  return true;
}

bool parseInto(uint8_t set, bool fromFile, char* why, size_t whyLen) {
  JsonDocument doc;
  DeserializationError err;
  if (fromFile) {
    File f = LittleFS.open(kPath, "r");
    if (!f) {
      snprintf(why, whyLen, "no se pudo abrir %s", kPath);
      return false;
    }
    err = deserializeJson(doc, f);
    f.close();
  } else {
    err = deserializeJson(doc, kDefaultJson);
  }
  if (err) {
    snprintf(why, whyLen, "JSON: %s", err.c_str());
    return false;
  }
  uint8_t count = 0;
  if (!parse(doc, g_sets[set], &count, why, whyLen)) return false;
  g_count = count;
  return true;
}

}  // namespace

bool load(char* error, size_t errorLen) {
  if (g_sets[0] == nullptr) {
    for (Page*& s : g_sets) {
      s = static_cast<Page*>(heap_caps_calloc(kMaxPages, sizeof(Page), MALLOC_CAP_SPIRAM));
      if (s == nullptr) s = static_cast<Page*>(calloc(kMaxPages, sizeof(Page)));
    }
  }

  char why[96] = "";
  const uint8_t next = g_active ^ 1;
  const uint8_t prevCount = g_count;
  bool fileOk = true;

  if (LittleFS.exists(kPath)) {
    if (parseInto(next, true, why, sizeof(why))) {
      g_active = next;
      g_fromFile = true;
      Serial.printf("[deck] %s: %u paginas\n", kPath, g_count);
      return true;
    }
    fileOk = false;
    g_count = prevCount;
    Serial.printf("[deck] %s NO VALE: %s\n", kPath, why);
    if (error != nullptr) strlcpy(error, why, errorLen);
    // Si ya habia una configuracion cargada, se queda la que habia.
    if (prevCount > 0) return false;
  }

  char why2[96] = "";
  if (!parseInto(next, false, why2, sizeof(why2))) {
    // No deberia pasar nunca: es un error de compilacion del JSON embebido.
    Serial.printf("[deck] configuracion embebida rota: %s\n", why2);
    return false;
  }
  g_active = next;
  g_fromFile = false;
  Serial.printf("[deck] configuracion embebida: %u paginas\n", g_count);
  return fileOk;
}

bool fromFile() { return g_fromFile; }

uint8_t pageCount() { return g_count; }

const Page& page(uint8_t index) {
  if (g_count == 0 || g_sets[g_active] == nullptr) return g_emptyPage;
  return g_sets[g_active][index < g_count ? index : 0];
}

}  // namespace deck
