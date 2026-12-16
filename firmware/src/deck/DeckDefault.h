// Configuracion embebida de la Deck: la que se usa si /deck.json no existe.
// Mismo formato que el archivo (ver docs/protocolo-usb.md). Copia en
// tools/deck.example.json, con dos teclas mas de ejemplo para la app.
#pragma once

namespace deck {

constexpr const char* kDefaultJson = R"json(
{
  "pages": [
    {
      "name": "Inicio",
      "keys": [
        {"label": "Escritorio", "hint": "Win+D", "color": "#2F6FB0", "action": {"type": "hotkey", "keys": "win+d"}},
        {"label": "Explorador", "hint": "Win+E", "color": "#2F6FB0", "action": {"type": "hotkey", "keys": "win+e"}},
        {"label": "Recorte", "hint": "Win+Mayus+S", "color": "#2F6FB0", "action": {"type": "hotkey", "keys": "win+shift+s"}},
        {"label": "Tareas", "hint": "Ctrl+Mayus+Esc", "color": "#2F6FB0", "action": {"type": "hotkey", "keys": "ctrl+shift+esc"}},
        {"label": "Ajustes", "hint": "Win+I", "color": "#2F6FB0", "action": {"type": "hotkey", "keys": "win+i"}},

        {"label": "Anterior", "color": "#7A4FB5", "action": {"type": "media", "key": "prev"}},
        {"label": "Play/Pausa", "color": "#7A4FB5", "action": {"type": "media", "key": "playpause"}},
        {"label": "Siguiente", "color": "#7A4FB5", "action": {"type": "media", "key": "next"}},
        {"label": "Silencio", "color": "#7A4FB5", "action": {"type": "media", "key": "mute"}},
        {"label": "Calculad.", "color": "#7A4FB5", "action": {"type": "media", "key": "calculator"}},

        {"label": "Vol -", "color": "#7A4FB5", "action": {"type": "media", "key": "voldown"}},
        {"label": "Vol +", "color": "#7A4FB5", "action": {"type": "media", "key": "volup"}},
        {"label": "Copiar", "hint": "Ctrl+C", "color": "#3E8E5A", "action": {"type": "hotkey", "keys": "ctrl+c"}},
        {"label": "Pegar", "hint": "Ctrl+V", "color": "#3E8E5A", "action": {"type": "hotkey", "keys": "ctrl+v"}},
        {"label": "Mas >", "color": "#5A6470", "action": {"type": "page", "page": "next"}}
      ]
    },
    {
      "name": "Teclas F",
      "keys": [
        {"label": "F13", "color": "#2A8C8C", "action": {"type": "hotkey", "keys": "f13"}},
        {"label": "F14", "color": "#2A8C8C", "action": {"type": "hotkey", "keys": "f14"}},
        {"label": "F15", "color": "#2A8C8C", "action": {"type": "hotkey", "keys": "f15"}},
        {"label": "F16", "color": "#2A8C8C", "action": {"type": "hotkey", "keys": "f16"}},
        {"label": "F17", "color": "#2A8C8C", "action": {"type": "hotkey", "keys": "f17"}},
        {"label": "F18", "color": "#2A8C8C", "action": {"type": "hotkey", "keys": "f18"}},
        {"label": "F19", "color": "#2A8C8C", "action": {"type": "hotkey", "keys": "f19"}},
        {"label": "F20", "color": "#2A8C8C", "action": {"type": "hotkey", "keys": "f20"}},
        {"label": "F21", "color": "#2A8C8C", "action": {"type": "hotkey", "keys": "f21"}},
        {"label": "F22", "color": "#2A8C8C", "action": {"type": "hotkey", "keys": "f22"}},
        {"label": "F23", "color": "#2A8C8C", "action": {"type": "hotkey", "keys": "f23"}},
        {"label": "F24", "color": "#2A8C8C", "action": {"type": "hotkey", "keys": "f24"}},
        {"label": "MQTT", "hint": "prueba", "color": "#C8752A", "action": {"type": "mqtt", "payload": "p2k13"}},
        null,
        {"label": "< Inicio", "color": "#5A6470", "action": {"type": "page", "page": "home"}}
      ]
    }
  ]
}
)json";

}  // namespace deck
