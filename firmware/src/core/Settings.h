// Configuracion persistente en NVS (Preferences).
//
// Vive en NVS, que ademas es donde WiFiManager guarda las credenciales de red.
// LittleFS existe en esta placa pero es solo para la configuracion del deck que
// escribe la app de Windows. Ya no hay calibracion tactil: el FT6336U es
// capacitivo y devuelve pixeles.
//
// El nombre y el indice del dispositivo son configurables para poder tener
// varios sin recompilar; los topicos se construyen a partir del indice.
#pragma once

#include <Arduino.h>

namespace settings {

struct Config {
  char deviceName[24];
  char deviceId[8];
  char mqttServer[40];
  uint16_t mqttPort;
  char mqttUser[24];
  char mqttPass[40];

  int8_t theme;      // -1 automatico, 0 claro, 1 oscuro
  bool ampm;
  // Brillo del panel en %, a plena luz y a oscuras. El TEMT6000 interpola
  // entre los dos en escala logaritmica.
  uint8_t brightnessMax;
  uint8_t brightnessMin;
  uint8_t volume;  // altavoz, 0..100
};

void begin();
void save();

const Config& config();
Config& mutableConfig();  // modificar y llamar save()

// Topicos derivados del indice del dispositivo. Punteros estables tras begin().
const char* topicTemperature();
const char* topicHumidity();
const char* topicTheme();
const char* topicAmPm();
const char* topicScenes();
const char* topicDeck();  // teclas MQTT de la Deck (evento, sin retain)

// Borra toda la configuracion (lo dispara mantener la tecla fisica al arrancar).
void factoryReset();

}  // namespace settings
