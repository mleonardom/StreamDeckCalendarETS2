// Ejecuta la accion de una tecla de la Deck.
//
// Las acciones de pagina no pasan por aqui: las resuelve DeckScreen, que es
// quien sabe que pagina se ve.
#pragma once

#include "deck/DeckConfig.h"

namespace deck {

void run(const Action& action);

}  // namespace deck
