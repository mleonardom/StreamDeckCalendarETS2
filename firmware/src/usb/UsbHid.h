// Teclado y teclas multimedia por el USB nativo (TinyUSB, ARDUINO_USB_MODE=0).
//
// Windows ve un dispositivo compuesto: el puerto COM de siempre (Serial, CDC),
// un teclado HID y un "Consumer Control" HID (volumen, reproduccion...). No
// hace falta driver ni app: las teclas de la Deck funcionan solas.
//
// Los objetos HID son globales en UsbHid.cpp A PROPOSITO: registran su
// interfaz en el constructor, y el core arranca el USB (USB.begin()) antes de
// setup() por ARDUINO_USB_CDC_ON_BOOT. Creados mas tarde, no entrarian en el
// descriptor y Windows no los veria.
//
// Las teclas van por CODIGO DE USO HID (posicion fisica), no por caracter:
// asi no dependen de la distribucion de teclado de Windows. Escribir texto
// ("hola") si depende de ella; por eso la accion `text` ira por la app (fase 6).
#pragma once

#include <Arduino.h>

namespace usbhid {

// Modificadores, combinables con |. Son los izquierdos.
constexpr uint8_t kCtrl = 0x01;
constexpr uint8_t kShift = 0x02;
constexpr uint8_t kAlt = 0x04;
constexpr uint8_t kWin = 0x08;

// Algunos codigos de uso HID (tabla 0x07, "Keyboard/Keypad").
namespace key {
constexpr uint8_t A = 0x04;  // A..Z = 0x04..0x1D
constexpr uint8_t letter(char c) { return uint8_t(A + (c - 'a')); }
constexpr uint8_t Enter = 0x28;
constexpr uint8_t Esc = 0x29;
constexpr uint8_t Tab = 0x2B;
constexpr uint8_t Space = 0x2C;
constexpr uint8_t PrintScreen = 0x46;
constexpr uint8_t F1 = 0x3A;   // F1..F12 = 0x3A..0x45
constexpr uint8_t F13 = 0x68;  // F13..F24 = 0x68..0x73
}  // namespace key

// Codigos de uso "Consumer" (tabla 0x0C), los mismos que CONSUMER_CONTROL_* del
// core. Copiados aqui para no depender de las cabeceras de TinyUSB, que no
// existen en el entorno sd-diag.
namespace media {
constexpr uint16_t Next = 0x00B5;
constexpr uint16_t Previous = 0x00B6;
constexpr uint16_t PlayPause = 0x00CD;
constexpr uint16_t Mute = 0x00E2;
constexpr uint16_t VolumeUp = 0x00E9;
constexpr uint16_t VolumeDown = 0x00EA;
constexpr uint16_t Calculator = 0x0192;
}  // namespace media

void begin();

// true si el PC ha configurado el USB (cable conectado y enumerado).
bool ready();

// Pulsa y suelta una combinacion: modificadores + una tecla (0 = solo
// modificadores).
void tapKey(uint8_t mods, uint8_t usage);

// Pulsa y suelta una tecla multimedia (tabla 0x0C, "Consumer").
void tapMedia(uint16_t usage);

}  // namespace usbhid
