#include "deck/DeckConfig.h"

#include "usb/UsbHid.h"

namespace deck {
namespace {

namespace k = usbhid::key;
namespace m = usbhid::media;
using usbhid::kCtrl;
using usbhid::kShift;
using usbhid::kWin;

// Colores por familia de accion (RGB565), apagados para que el rotulo blanco
// se lea con los dos temas.
constexpr uint16_t kSystem = 0x2B76;  // #2F6FB0 azul
constexpr uint16_t kMedia = 0x7A76;   // #7A4FB5 morado
constexpr uint16_t kEdit = 0x3C6B;    // #3E8E5A verde
constexpr uint16_t kHome = 0xCBA5;    // #C8752A naranja: MQTT / casa
constexpr uint16_t kNav = 0x5B2E;     // #5A6470 gris: paginas
constexpr uint16_t kFKeys = 0x2C71;   // #2A8C8C turquesa

constexpr Key hotkey(const char* label, const char* hint, uint16_t color, uint8_t mods,
                     uint8_t usage) {
  return {label, hint, color, {ActionType::Hotkey, mods, usage, nullptr}};
}
constexpr Key media(const char* label, uint16_t usage) {
  return {label, "", kMedia, {ActionType::Media, 0, usage, nullptr}};
}
constexpr Key toPage(const char* label, uint8_t target) {
  return {label, "", kNav, {ActionType::Page, 0, target, nullptr}};
}
constexpr Key mqtt(const char* label, const char* hint, const char* payload) {
  return {label, hint, kHome, {ActionType::Mqtt, 0, 0, payload}};
}
constexpr Key empty() { return {"", "", 0, {ActionType::None, 0, 0, nullptr}}; }
constexpr Key fkey(const char* label, uint8_t n) {
  return hotkey(label, "", kFKeys, 0, uint8_t(k::F13 + (n - 13)));
}

const Page kPages[] = {
    {"Inicio",
     {
         hotkey("Escritorio", "Win+D", kSystem, kWin, k::letter('d')),
         hotkey("Explorador", "Win+E", kSystem, kWin, k::letter('e')),
         hotkey("Recorte", "Win+Mayus+S", kSystem, kWin | kShift, k::letter('s')),
         hotkey("Tareas", "Ctrl+Mayus+Esc", kSystem, kCtrl | kShift, k::Esc),
         hotkey("Ajustes", "Win+I", kSystem, kWin, k::letter('i')),

         media("Anterior", m::Previous),
         media("Play/Pausa", m::PlayPause),
         media("Siguiente", m::Next),
         media("Silencio", m::Mute),
         media("Calculad.", m::Calculator),

         media("Vol -", m::VolumeDown),
         media("Vol +", m::VolumeUp),
         hotkey("Copiar", "Ctrl+C", kEdit, kCtrl, k::letter('c')),
         hotkey("Pegar", "Ctrl+V", kEdit, kCtrl, k::letter('v')),
         toPage("Mas >", 1),
     }},
    {"Teclas F",
     {
         // F13..F24 no existen en el teclado: sirven para asignar atajos en
         // OBS, Discord, AutoHotkey... sin chocar con nada.
         fkey("F13", 13), fkey("F14", 14), fkey("F15", 15), fkey("F16", 16), fkey("F17", 17),
         fkey("F18", 18), fkey("F19", 19), fkey("F20", 20), fkey("F21", 21), fkey("F22", 22),
         fkey("F23", 23), fkey("F24", 24),
         mqtt("MQTT", "prueba", "p2k13"),
         empty(),
         toPage("< Inicio", 0),
     }},
};

}  // namespace

uint8_t pageCount() { return sizeof(kPages) / sizeof(kPages[0]); }

const Page& page(uint8_t index) { return kPages[index < pageCount() ? index : 0]; }

}  // namespace deck
