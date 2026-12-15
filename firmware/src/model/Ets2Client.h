// Cliente del ETS2 Telemetry Web Server de Funbit.
//
// El servidor es una aplicacion de PC de terceros que lee la memoria compartida
// del SDK de SCS y la expone como JSON en http://<ip>:25555/api/ets2/telemetry.
// Hay que instalarla aparte en el PC del juego; no forma parte de este proyecto.
//
// Portado de ETS2Board/src/app/game/ets2.cpp, conservando su principio de oro:
// no se toca el estado hasta confirmar que el parseo fue bien, para seguir
// mostrando el ultimo dato valido ante un fallo transitorio.
#pragma once

#include <Arduino.h>

#include "model/Ets2State.h"

namespace ets2 {

// host/puerto salen de core/Settings (configurables desde el portal).
void begin(const char* host, uint16_t port, bool useMiles);

// Reconfigura el destino sin reiniciar.
void setEndpoint(const char* host, uint16_t port);
void setUseMiles(bool miles);

// Hace un GET y, si va bien, actualiza `state`. Devuelve el estado del enlace.
// Solo debe llamarse desde la tarea de red (core 0): bloquea en el socket.
LinkState poll(Ets2State& state);

// Milisegundos que conviene esperar antes del siguiente poll() para el estado
// dado, aplicando el backoff de fallos consecutivos.
uint32_t nextDelayMs(LinkState link);

#ifdef PERF_LOG
uint32_t lastHttpMs();
uint32_t lastParseMs();
#endif

}  // namespace ets2
