// Configuracion persistente de la personalidad de TABLERO.
//
// Vive aparte de core/Settings.h (que es la del escritorio) a proposito, y por
// la misma razon que Cluster.h vive aparte de Theme.h: asi el modulo heredado
// de MultyDeskV2 se puede copiar verbatim y seguir sincronizado con su origen,
// sin que cada actualizacion obligue a rehacer un merge a mano.
//
// Son dos espacios de NVS distintos ("ets2" y el del escritorio); abrir dos
// manejadores de Preferences no tiene coste apreciable.
//
// Regla que se hereda y no se rompe: aqui NO se guardan credenciales.
#pragma once

#include <Arduino.h>

namespace dashcfg {

struct Config {
  char host[40];  // IP o nombre del PC con el servidor de Funbit
  uint16_t port;
  bool useMiles;
  uint8_t page;  // pagina del tablero mostrada al arrancar (0..2)
};

void begin();

const Config& config();

void setHost(const char* host);
void setPort(uint16_t port);
void setUseMiles(bool miles);
void setPage(uint8_t page);

}  // namespace dashcfg
