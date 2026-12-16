// Configuracion de la Deck: paginas de 15 teclas (5x3) con rotulo, color,
// icono y accion, mas lo que hacen los dos encoders en cada pagina.
//
// Se carga de /deck.json (LittleFS), que escribe la app de Windows. Si el
// archivo no existe o no se puede leer, se usa la configuracion embebida
// (DeckDefault.h), que esta en el MISMO formato: un solo parser y un ejemplo
// vivo del esquema. El esquema esta en docs/protocolo-usb.md.
//
// Todo vive en PSRAM con buffers de tamano fijo: la UI lee los rotulos sin
// reservar memoria al pintar.
#pragma once

#include <Arduino.h>

#include "Layout.h"

namespace deck {

constexpr uint8_t kMaxPages = 32;
constexpr uint8_t kEncoders = 2;
constexpr size_t kLabelLen = 24;
constexpr size_t kIconLen = 24;
constexpr size_t kArgLen = 48;

enum class ActionType : uint8_t {
  None,    // hueco: no se dibuja ni responde
  Hotkey,  // combinacion de teclas por HID
  Media,   // tecla multimedia por HID (Consumer Control)
  Page,    // ir a otra pagina: code = indice o uno de los kPage* de abajo
  Mqtt,    // publicar arg en displays/deck/<id>
  Launch,  // abrir un programa: lo hace la APP (evento por el canal vendor)
  Text,    // escribir texto: lo hace la APP (depende del teclado de Windows)
};

// Paginas relativas para ActionType::Page.
constexpr uint16_t kPageNext = 0xFF01;
constexpr uint16_t kPagePrev = 0xFF02;
constexpr uint16_t kPageHome = 0xFF03;

struct Action {
  ActionType type = ActionType::None;
  uint8_t mods = 0;    // Hotkey: usbhid::kCtrl | kShift | ...
  uint16_t code = 0;   // Hotkey: uso HID; Media: uso Consumer; Page: pagina
  char arg[kArgLen] = {};  // Mqtt: payload. Launch/Text: solo para el log
};

struct Key {
  char label[kLabelLen] = {};  // rotulo principal
  char hint[kLabelLen] = {};   // segunda linea, pequena; puede ir vacia
  char icon[kIconLen] = {};    // nombre del icono (/icons/<icon>.bin) o vacio
  uint16_t color = 0;          // fondo de la tecla, RGB565
  Action action;
};

enum class EncInput : uint8_t { Left, Right, Press, Count };

struct Page {
  char name[kLabelLen] = {};
  Key keys[layout::deck::kCount];
  Action encoders[kEncoders][uint8_t(EncInput::Count)];
};

// Carga /deck.json o, si falta o falla, la configuracion embebida. Se puede
// volver a llamar (la app pide recargar tras subir un archivo). Devuelve false
// si /deck.json existia pero no valia; en `error` queda el motivo.
bool load(char* error = nullptr, size_t errorLen = 0);

// true si la configuracion activa viene de /deck.json.
bool fromFile();

uint8_t pageCount();
const Page& page(uint8_t index);

}  // namespace deck
