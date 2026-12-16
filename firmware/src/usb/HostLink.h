// Canal con la app de Windows: un HID "vendor" (pagina de uso 0xFF00, informe
// 6) dentro del mismo USB compuesto que el teclado. La app encuentra la placa
// por VID/PID y pagina de uso, sin elegir puerto COM, y el log de Serial no se
// mezcla con el protocolo.
//
// Tramas de 63 bytes en las dos direcciones:
//
//   [0] orden  [1] secuencia  [2] longitud (0-60)  [3..62] datos
//
// El contrato completo (ordenes, codigos de estado, formato de /deck.json y de
// los iconos) esta en docs/protocolo-usb.md. Cambiar algo aqui obliga a
// cambiarlo alli y en la app.
//
// Todo se atiende desde el bucle de UI (poll()): asi la recarga de la
// configuracion no compite con el pintado de la Deck.
#pragma once

#include <Arduino.h>

#include "deck/DeckConfig.h"

namespace hostlink {

void begin();

// Atiende las tramas pendientes. Llamar en cada vuelta del bucle de UI.
void poll();

// true si la app ha dado senales en los ultimos 5 s (manda HELLO cada 2 s).
bool appConnected();

// true una vez tras una recarga de la configuracion pedida por la app: la UI
// debe repintar la Deck.
bool takeReload();

// Avisos a la app (solo si esta conectada). `input` de encoder: 0 izquierda,
// 1 derecha, 2 pulsar.
void sendKeyEvent(uint8_t page, uint8_t key, deck::ActionType type, bool longPress);
void sendEncoderEvent(uint8_t page, uint8_t encoder, uint8_t input, deck::ActionType type);

}  // namespace hostlink
