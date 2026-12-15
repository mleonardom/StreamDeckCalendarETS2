// Configuracion de la Deck: paginas de 15 teclas (5x3) con rotulo, color y
// accion.
//
// FASE 3: la configuracion va EMBEBIDA (DeckConfig.cpp) para probar las
// acciones sin la app. En la fase 6 se cargara de /deck.json en LittleFS y
// esta quedara como configuracion de respaldo si el archivo no existe.
#pragma once

#include <Arduino.h>

#include "Layout.h"

namespace deck {

enum class ActionType : uint8_t {
  None,    // hueco: no se dibuja ni responde
  Hotkey,  // combinacion de teclas por HID
  Media,   // tecla multimedia por HID (Consumer Control)
  Page,    // ir a otra pagina de la Deck, en local
  Mqtt,    // publicar en el broker (topico displays/deck/<id>)
};

struct Action {
  ActionType type;
  uint8_t mods;         // Hotkey: usbhid::kCtrl | kShift | ...
  uint16_t code;        // Hotkey: uso HID de la tecla; Media: uso Consumer; Page: pagina
  const char* payload;  // Mqtt
};

struct Key {
  const char* label;  // rotulo principal
  const char* hint;   // segunda linea, pequena (p. ej. "Win+D"); puede ser ""
  uint16_t color;     // fondo de la tecla, RGB565
  Action action;
};

struct Page {
  const char* name;
  Key keys[layout::deck::kCount];
};

uint8_t pageCount();
const Page& page(uint8_t index);

}  // namespace deck
