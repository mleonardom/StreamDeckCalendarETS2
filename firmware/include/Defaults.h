// Valores por omision y constantes de configuracion de las dos personalidades.
//
// Todo esto es solo el arranque en frio: core/Settings (escritorio) y
// core/DashSettings (tablero) lo sobrescriben con lo que haya en NVS o en el
// portal de WiFiManager.
#pragma once

#include <Arduino.h>

// Las credenciales del broker NO se versionan. Copia secrets.example.h a
// secrets.h (que esta en .gitignore) y pon ahi las tuyas; si no existe, se
// intenta conectar sin autenticacion.
#if __has_include("secrets.h")
#include "secrets.h"
#else
#define MD_MQTT_USER ""
#define MD_MQTT_PASS ""
#endif

namespace defaults {

// El nombre con el que sale el portal cautivo y con el que se forma el
// clientId de MQTT.
// Mismo nombre e indice que MultyDeskETS2: este aparato lo REEMPLAZA, asi que
// hereda sus topicos (escenas en displays/confs/scenes/02, tema, clima...) y
// openHAB no necesita ningun cambio. No encender los dos a la vez: compartirian
// clientId de MQTT y el broker los echaria alternativamente.
constexpr const char* kDeviceName = "DeskScreen02";
constexpr const char* kDeviceId = "02";

// ---- Escritorio: broker y topicos -----------------------------------------
constexpr const char* kMqttServer = "192.168.86.100";
constexpr uint16_t kMqttPort = 1883;
constexpr const char* kMqttUser = MD_MQTT_USER;
constexpr const char* kMqttPass = MD_MQTT_PASS;

constexpr const char* kTopicHolidays[3] = {
    "displays/confs/holidays/0",
    "displays/confs/holidays/1",
    "displays/confs/holidays/2",
};
// Destino de las escenas al pulsar un boton. Este SI es compartido a proposito:
// lo que viaja es el valor de la escena ("ALLOFF", "OFFICE"...), que ya dice por
// si solo que hay que hacer, y a openHAB le da igual desde que pantalla se pidio.
constexpr const char* kTopicLightsScene = "lights/scenes";

// Los que dependen del indice del dispositivo se construyen en Settings:
//   displays/temp/<id>, displays/humid/<id>,
//   displays/confs/theme/<id>, displays/confs/ampm_mode/<id>,
//   displays/confs/scenes/<id>
//
// Las escenas ESTABAN en displays/confs/scenes, compartido con las demas
// pantallas de la casa; ahora cada una tiene el suyo para poder darles juegos de
// botones distintos. El topico viejo ya no se escucha: hay que cambiar la
// publicacion en openHAB o los botones se quedan vacios.

// Tope del campo "timer" de una escena, en segundos. Un valor mayor se ignora y
// la escena pasa a ser inmediata: mas vale un boton que hace lo de siempre que
// una cuenta atras de nueve horas que nadie recuerda haber armado.
constexpr uint16_t kSceneTimerMaxSec = 3600;

constexpr uint32_t kSensorIntervalMs = 30000;
// Extremos del brillo automatico (TEMT6000), en brillo PERCIBIDO. 8% quedaba
// demasiado oscuro con la curva cuadratica de Backlight, y 15% tambien en la
// carcasa con el cuarto a oscuras (16-dic-2026).
constexpr uint8_t kBrightnessMax = 100;
// Minimo con la barra de AUTO en x1; la barra lo mueve (ver autoBrightness()).
// Brillo percibido; con la curva cuadratica, 25 % = 6,3 % de PWM.
constexpr uint8_t kBrightnessMin = 25;

// Volumen del altavoz en % (0 = mudo). 50% = -20 dB en el DAC del ES8311.
constexpr uint8_t kVolume = 50;

// ---- Tablero: servidor de telemetria --------------------------------------
// El servidor de Funbit (ets2-telemetry-server) corriendo en el PC del juego.
//
// Este campo acepta NOMBRE DE HOST, no solo una IP: la URL se construye con la
// cadena tal cual y HTTPClient la resuelve por DNS. Poner el nombre del PC (o
// reservarle la IP en el router) evita que el tablero desaparezca el dia que
// cambie la concesion de DHCP.
constexpr const char* kTelemetryHost = "192.168.86.84";
constexpr uint16_t kTelemetryPort = 25555;
constexpr const char* kTelemetryPath = "/api/ets2/telemetry";

// Millas en vez de kilometros.
constexpr bool kUseMiles = false;

// Capacidad de deposito de reserva cuando el juego reporta 0 (camion sin datos
// todavia). 1200 L es el mayor de la flota base (Iveco S-Way y similares).
constexpr double kDefaultTankLitres = 1200.0;

// Camiones electricos: cambian la etiqueta de combustible a bateria.
constexpr const char* kEvTrucks[] = {"E-Tech T", "S BEV", "XF Electric", nullptr};

// ---- Cadencias ------------------------------------------------------------
constexpr uint16_t kPollDrivingMs = 100;   // 10 Hz con el camion en marcha
constexpr uint16_t kPollPausedMs = 1000;   // juego en pausa o en el menu
constexpr uint16_t kPollDownMs = 1000;     // servidor caido
constexpr uint16_t kPollDownMaxMs = 3000;  // backoff tras una racha de fallos
constexpr uint16_t kHttpConnectTimeoutMs = 100;
constexpr uint16_t kHttpReadTimeoutMs = 250;
constexpr uint8_t kMaxFailures = 5;        // fallos seguidos antes del backoff

// Antiguedad del ultimo dato valido. Pasado kStaleMs se APAGAN todos los
// testigos: dejar el freno de mano o el crucero encendidos con el enlace muerto
// es la clase de mentira que hace desconfiar de todo el tablero. Pasado
// kDeadMs los numeros pasan a "--".
constexpr uint32_t kStaleMs = 3000;
constexpr uint32_t kDeadMs = 10000;

// Si el servidor no informa del corte de inyeccion, escala de RPM por defecto.
constexpr uint16_t kDefaultRpmMax = 2500;
constexpr uint8_t kRedlinePct = 85;  // % de rpmMax donde empieza la zona roja

// ---- Interfaz -------------------------------------------------------------
constexpr uint16_t kBlinkMs = 250;         // medio periodo: parpadeo a 2 Hz
constexpr uint8_t kBrightness = 90;        // % de retroiluminacion
constexpr uint16_t kFadeMs = 400;

// Umbrales de la alerta de exceso, en km/h sobre el limite. La tolerancia y la
// retencion dan histeresis: sin ellas la alerta parpadea sola justo en el
// limite, que es exactamente donde uno conduce.
constexpr uint8_t kOverLimitTol = 3;
constexpr uint8_t kOverLimitDigits = 5;
constexpr uint8_t kOverLimitFrame = 15;
constexpr uint32_t kOverLimitHoldMs = 1000;

// Parpadeo de los intermitentes, generado por la interfaz. El servidor da el
// interruptor, no la lampara: a 10 Hz no se puede seguir el ciclo real.
constexpr uint16_t kBlinkerHalfMs = 360;  // ~1,4 Hz

// Suavizado exponencial del arco y de la barra de RPM (0..1 en centesimas).
constexpr uint8_t kSmoothingPct = 40;

}  // namespace defaults
