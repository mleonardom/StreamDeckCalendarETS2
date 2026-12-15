// Tarea de red unica, anclada al core 0, para las dos personalidades.
//
// Lleva WiFi y el portal de configuracion, el broker MQTT y el sensor HTU21D
// del escritorio, y el sondeo HTTP al servidor de telemetria del tablero. Todo
// ello bloquea en sockets o en delays de conversion: si estuviera en el core 1,
// cada sondeo seria un tiron visible en el render.
//
// La tarea corre SIEMPRE completa, este quien este en pantalla. El calendario
// tiene que llegar al dia al momento de salir, y el tablero tiene que poder
// detectar que el juego arranco sin que nadie lo mire.
#pragma once

#include <Arduino.h>

#include "core/Events.h"
#include "model/Ets2State.h"

namespace net {

// forcePortal: abre el portal de configuracion aunque haya credenciales
// guardadas (se activa manteniendo la tecla fisica al arrancar).
void begin(bool forcePortal);

// Drenar en bucle desde el bucle de interfaz.
bool pollEvent(NetEvent* out);

// Publicaciones MQTT del escritorio.
bool sendCommand(const UiCommand& cmd);

// Copia el ultimo estado de telemetria publicado. Devuelve false si no hay
// ninguno nuevo desde la llamada anterior.
bool takeState(Ets2State* out);

LinkState link();

}  // namespace net
