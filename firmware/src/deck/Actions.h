// Ejecuta en la placa las acciones que no necesitan a nadie mas: teclas HID,
// multimedia y MQTT.
//
// Las de pagina las resuelve DeckScreen (sabe que pagina se ve), y las de la
// app (Launch, Text) viajan como evento por usb/HostLink.
#pragma once

#include "deck/DeckConfig.h"

namespace deck {

// true si la accion es de las que ejecuta la placa (y se ha ejecutado).
bool runLocal(const Action& action);

// true si la accion la tiene que ejecutar la app de Windows.
inline bool needsApp(const Action& a) {
  return a.type == ActionType::Launch || a.type == ActionType::Text;
}

}  // namespace deck
