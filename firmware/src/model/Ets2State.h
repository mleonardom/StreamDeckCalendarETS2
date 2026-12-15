// Estado del camion, ya interpretado y listo para dibujar.
//
// Struct plano a proposito: es lo unico que cruza del core 0 (red) al core 1
// (interfaz), y por ahi no pueden viajar JsonDocument, String ni punteros a
// memoria de la tarea de red. Asi la interfaz no necesita mutex.
#pragma once

#include <Arduino.h>

// Estado del enlace con el juego. El orden va de peor a mejor.
enum class LinkState : uint8_t {
  Boot,        // todavia no se ha intentado nada
  NoWifi,      // sin red
  ServerDown,  // el servidor de Funbit no responde
  GameOff,     // responde, pero ETS2 no esta conectado
  Paused,      // el juego esta en pausa o en un menu
  Driving,     // datos vivos
};

constexpr uint16_t kNoValue = 0xFFFF;

struct Ets2State {
  bool electricOn = false;  // contacto dado
  bool isEV = false;        // camion electrico: la etiqueta pasa de DIESEL a BATERIA
  char truck[28] = "";      // "Scania R 730 V8"

  uint16_t speed = 0;
  uint16_t cruise = 0;  // 0 = crucero apagado
  uint16_t limit = 0;   // 0 = sin limite conocido
  uint16_t rpm = 0;
  uint16_t rpmMax = 0;  // 0 = el servidor no lo dio; usar kDefaultRpmMax
  int8_t gear = 0;      // <0 marcha atras, 0 punto muerto, >0 marcha

  uint8_t fuelPct = 0;
  uint16_t fuelRange = 0;  // autonomia restante
  bool fuelWarn = false;

  uint16_t etaDist = 0;              // distancia restante
  uint16_t etaMin = kNoValue;        // minutos restantes; kNoValue = sin ruta
  uint16_t gameTimeMin = kNoValue;   // hora del juego en minutos desde medianoche

  // Testigos. Los intermitentes son el INTERRUPTOR (blinkerLeftOn), no la
  // lampara (blinkerLeftActive): a 10 Hz es imposible seguir el ciclo real de
  // ~1,5 Hz de la lampara por muestreo, asi que el parpadeo lo hace la interfaz.
  bool blinkLeft = false;
  bool blinkRight = false;
  bool airWarn = false;
  bool airEmerg = false;
  bool lowBeam = false;
  bool highBeam = false;
  bool parkingLight = false;
  bool brakeLights = false;
  bool beacon = false;
  bool parkBrake = false;

  uint32_t stamp = 0;  // millis() del ultimo parseo con exito
};

// Etiqueta de la caja de marcha: "R", "N", "1".."12".
inline const char* gearLabel(int8_t gear, char* buf, size_t len) {
  if (gear < 0) {
    snprintf(buf, len, "R");
  } else if (gear == 0) {
    snprintf(buf, len, "N");
  } else {
    snprintf(buf, len, "%d", gear);
  }
  return buf;
}
