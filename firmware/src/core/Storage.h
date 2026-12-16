// LittleFS en la particion "littlefs" (~7,9 MB, ver partitions.csv).
//
// Solo para lo que escribe la app de Windows: /deck.json y /icons/*.bin. La
// configuracion de la placa sigue en NVS y las fuentes en PROGMEM (loadFont()
// desde un sistema de archivos cuesta 40-60 ms por llamada).
#pragma once

#include <Arduino.h>

namespace storage {

// Monta el sistema de archivos; la primera vez lo formatea (vacio). false si
// no se pudo: la Deck usa entonces su configuracion embebida.
bool begin();
bool ready();

uint32_t totalBytes();
uint32_t usedBytes();

// Rutas que la app puede escribir o borrar: "/deck.json" e
// "/icons/<nombre>.bin" con nombre de 1-20 caracteres [a-z0-9_-]. Todo lo
// demas se rechaza, para que un error de la app no pise nada inesperado.
bool isWritablePath(const char* path);

}  // namespace storage
