// StreamDeck -- tres pantallas sobre la LCDWIKI ES3C40P (ESP32-S3).
//
//   - CALENDARIO: calendario, reloj, clima y escenas (de MultyDeskETS2).
//   - TABLERO   : ETS2, en cuanto el servidor de telemetria da juego.
//   - DECK      : botonera configurable al estilo Stream Deck.
//
// Quien manda lo decide ui/ModeManager: el juego lleva al tablero y el boton
// fisico recorre las tres. Las tres interfaces existen siempre y conservan su
// estado; lo que cambia es a cual se le pide que dibuje. Cambiar de pantalla
// cuesta un fillScreen y un repintado completo.
//
// Reparto de trabajo:
//   core 1 (este loop) : tactil, boton, luz, modelo de interfaz y render
//   core 0 (net::task) : WiFi, MQTT, NTP, sensor HTU21D y sondeo de telemetria
//
// El tactil (core 1) y el HTU21D (core 0) comparten bus I2C: todo acceso pasa
// por el mutex de hw/I2cBus.
//
// Nada de lo que pasa en el core 0 puede congelar la pantalla: solo cruzan
// structs planos por dos colas y un buzon.

#include <Arduino.h>
#include <esp_heap_caps.h>

#include "Defaults.h"
#include "Layout.h"
#include "Pins.h"
#include "core/Canvas.h"
#include "core/Cluster.h"
#include "core/DashSettings.h"
#include "core/Display.h"
#include "core/Events.h"
#include "core/Fonts.h"
#include "core/Settings.h"
#include "core/Theme.h"
#include "core/Storage.h"
#include "deck/DeckConfig.h"
#include "hw/Audio.h"
#include "hw/Encoders.h"
#include "hw/I2cBus.h"
#include "hw/KeyButton.h"
#include "hw/LightSensor.h"
#include "hw/TouchInput.h"
#include "model/CalendarModel.h"
#include "model/Ets2State.h"
#include "model/HolidayStore.h"
#include "model/SceneStore.h"
#include "model/SceneTimers.h"
#include "model/TimeService.h"
#include "net/NetTask.h"
#include "ui/Dashboard.h"
#include "ui/DeckScreen.h"
#include "ui/ModeManager.h"
#include "ui/ScreenMain.h"
#include "ui/SettingsScreen.h"
#include "usb/HostLink.h"
#include "usb/UsbHid.h"

#ifdef SEED_FIXTURES
#include "dev/Fixtures.h"
#endif
#ifdef SCREEN_DUMP
#include "dev/ScreenDump.h"
#endif

// Marca de arranque: con -DBOOT_TRACE imprime y VACIA el buffer antes de seguir,
// para que si la etapa siguiente cuelga el chip, la ultima linea del log diga
// donde. Sin el flag no cuesta nada.
#ifdef BOOT_TRACE
#define BOOT_MARK(what)                       \
  do {                                        \
    Serial.printf("[boot] >> %s\n", what);   \
    Serial.flush();                           \
    delay(20);                                \
  } while (0)
#else
#define BOOT_MARK(what) \
  do {                  \
  } while (0)
#endif

namespace {

ScreenMain screen;      // calendario
Dashboard dashboard;    // tablero de ETS2
DeckScreen deckScreen;        // botonera
SettingsScreen settingsScreen;  // brillo y volumen
ModeManager modes;
KeyButton key;
LightSensor lightSensor;

Ets2State telemetry;
LinkState linkState = LinkState::Boot;

uint32_t lastTouchPoll = 0;
uint32_t lastSlowPoll = 0;
bool holidaysDirty = false;
uint32_t holidaysSaveAt = 0;

void heapReport(const char* when) {
  Serial.printf("[heap] %-22s interna libre=%7u mayor bloque=%7u | PSRAM libre=%8u\n", when,
                heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

// Brillo segun la luz ambiente: interpola entre el minimo y el maximo
// configurados con el nivel LOGARITMICO del TEMT6000.
//
// La barra de AUTO (lightGain) mueve tambien el MINIMO, 2,5 puntos por paso:
// con el cuarto a oscuras el sensor esta en su suelo, la ganancia no tiene
// nada que multiplicar, y sin esto la barra no cambiaba nada. Con -8..16
// pasos y brightnessMin = 25: de 5 % (abajo) a 65 % (arriba).
constexpr float kMinPerGainStep = 2.5f;

uint8_t autoBrightness() {
  const auto& cfg = settings::config();
  const float hi = cfg.brightnessMax;
  const float lo = constrain(cfg.brightnessMin + kMinPerGainStep * cfg.lightGain, 5.0f, hi);
  const float pct = lo + (hi - lo) * lightSensor.level();
  return uint8_t(pct + 0.5f);
}

// En automatico, lo que se ajusta en Ajustes es la sensibilidad del sensor
// (compensa la carcasa), que ya va dentro de level(). En manual, el sensor no
// manda y el brillo es el que se eligio.
uint8_t targetBrightness() {
  const auto& cfg = settings::config();
  return cfg.brightnessManual ? cfg.brightnessManualPct : autoBrightness();
}

bool brightnessManual() { return settings::config().brightnessManual; }

void setBrightnessManual(bool manual) {
  settings::mutableConfig().brightnessManual = manual;
  settings::save();
  Backlight::fadeTo(targetBrightness(), 300);
  Serial.printf("[brillo] modo %s (%u%%)\n", manual ? "manual" : "automatico", targetBrightness());
}

uint8_t manualBrightness() { return settings::config().brightnessManualPct; }

void setManualBrightness(uint8_t pct, bool save) {
  settings::mutableConfig().brightnessManualPct = pct;
  Backlight::fadeTo(targetBrightness(), 120);
  if (save) {
    settings::save();
    Serial.printf("[brillo] manual %u%%\n", pct);
  }
}

// Desde Ajustes: nueva compensacion del sensor. El brillo responde al
// instante; el tema, en el siguiente slowPoll y con su espera de 4 s.
void setLightGain(int8_t steps, bool save) {
  settings::mutableConfig().lightGain = steps;
  lightSensor.setGain(steps, false);
  Backlight::fadeTo(targetBrightness(), 120);
  if (save) {
    settings::save();
    Serial.printf("[luz] compensacion x%.2f: %.0f mV -> %.0f mV, brillo %u%%\n",
                  LightSensor::gainOf(steps), lightSensor.millivolts(),
                  lightSensor.effectiveMillivolts(), targetBrightness());
  }
}

int8_t lightGain() { return settings::config().lightGain; }

void enterMode(AppMode mode);

void closeSettings() {
  settingsScreen.flush();
  modes.closeSettings();
  enterMode(modes.mode());
}

// ---------------------------------------------------------------------------
// Cambio de personalidad
// ---------------------------------------------------------------------------

void enterMode(AppMode mode) {
  switch (mode) {
    case AppMode::Dashboard:
      display::tft.fillScreen(cluster::kBg);
      dashboard.forceRedraw();
      dashboard.tick(canvas, telemetry, linkState, millis());
      break;
    case AppMode::Calendar:
      // redrawAll ya hace su propio fillScreen con el color del tema activo,
      // que puede ser claro u oscuro.
      screen.redrawAll(canvas);
      break;
    case AppMode::Deck:
      deckScreen.redrawAll(canvas);
      break;
    case AppMode::Settings:
      settingsScreen.redrawAll(canvas);
      break;
  }
}

// Repinta la pantalla visible si depende del tema (el tablero no: es siempre
// oscuro). Las demas se repintan enteras al volver a ellas.
void redrawThemed() {
  if (modes.mode() == AppMode::Calendar) screen.redrawAll(canvas);
  if (modes.mode() == AppMode::Deck) deckScreen.redrawAll(canvas);
  if (modes.mode() == AppMode::Settings) settingsScreen.redrawAll(canvas);
}

// ---------------------------------------------------------------------------
// Escritorio
// ---------------------------------------------------------------------------

void applyTheme(int8_t theme) {
  // theme: -1 automatico, 0 claro, 1 oscuro.
  bool changed;
  if (theme < 0) {
    theme::setAutomatic(true);
    changed = theme::setActive(lightSensor.isDark() ? ThemeId::Dark : ThemeId::Light);
  } else {
    theme::setAutomatic(false);
    changed = theme::setActive(theme == 0 ? ThemeId::Light : ThemeId::Dark);
  }

  settings::mutableConfig().theme = theme;
  settings::save();

  screen.onThemeChanged();
  if (changed) redrawThemed();
}

void cycleTheme() {
  // Automatico -> el tema contrario al que se ve -> el otro fijo -> Automatico.
  //
  // El orden fijo del firmware anterior (Auto -> Claro -> Oscuro) tenia un
  // toque "muerto": con el automatico en claro, pasar a Claro fijo solo cambia
  // el icono y parece que el boton no responde. Asi el primer toque siempre
  // cambia la pantalla; solo el ultimo (volver a Auto) cambia nada mas que el
  // icono, porque el automatico coincide con el tema fijo que habia.
  const ThemeId autoLook = lightSensor.isDark() ? ThemeId::Dark : ThemeId::Light;
  int8_t next;
  if (theme::isAutomatic()) {
    next = theme::activeId() == ThemeId::Light ? 1 : 0;
  } else if (theme::activeId() != autoLook) {
    next = autoLook == ThemeId::Light ? 0 : 1;
  } else {
    next = -1;
  }
  Serial.printf("[tema] toque -> %s\n",
                next < 0 ? "automatico" : (next == 0 ? "claro" : "oscuro"));
  applyTheme(next);

  UiCommand cmd{};
  cmd.type = UiCommandType::PublishTheme;
  snprintf(cmd.payload, sizeof(cmd.payload), "%d", next < 0 ? -1 : next + 1);
  net::sendCommand(cmd);
}

// Publica el valor de una escena y deja el boton esperando confirmacion. Lo usan
// los dos caminos que acaban en el broker: el toque de una escena sin
// temporizador y el vencimiento de una cuenta atras.
void publishScene(uint8_t index) {
  UiCommand cmd{};
  cmd.type = UiCommandType::PublishScene;
  cmd.sceneIndex = index;
  strlcpy(cmd.payload, scenes::scene(index).value, sizeof(cmd.payload));

  screen.onSceneSending(index);
  if (!net::sendCommand(cmd)) {
    // La cola esta llena o la red no arranco: se avisa ya en vez de dejar el
    // boton colgado en "enviando".
    screen.onSceneResult(index, false);
  }
}

// Aviso en la franja de estado al armar o cancelar una escena. El boton ya lleva
// la cuenta atras, pero desde el otro lado de la habitacion solo se ve que algo
// cambio de color; el texto dice QUE se va a ejecutar y cuando.
void announceScene(uint8_t index, const char* what, uint16_t secs) {
  char msg[40];
  if (secs == 0) {
    snprintf(msg, sizeof(msg), "%s: %s", scenes::scene(index).label, what);
  } else {
    snprintf(msg, sizeof(msg), "%s %s %u:%02u", scenes::scene(index).label, what, secs / 60,
             secs % 60);
  }
  screen.status().set(msg, StatusLevel::Info, 3000);
}

void onSceneAction(uint8_t index, bool longPress) {
  if (scenetimers::active(index)) {
    // Ya hay cuenta atras corriendo: el toque corto se arrepiente y mantener
    // pulsado se salta la espera.
    scenetimers::cancel(index);
    if (longPress) {
      publishScene(index);
    } else {
      screen.onSceneIdle(index);
      announceScene(index, "cancelado", 0);
    }
    return;
  }

  // Sin "timer", o con el pero manteniendo pulsado: al broker directamente.
  const uint16_t secs = scenes::scene(index).timerSec;
  if (secs == 0 || longPress || !scenetimers::start(index, millis())) {
    publishScene(index);
    return;
  }

  screen.onSceneArmed(index);
  announceScene(index, "en", secs);
}

void onWidgetAction(WidgetId id, bool longPress) {
  switch (id) {
    case WidgetId::ThemeButton:
      cycleTheme();
      break;

    case WidgetId::Clock: {
      const bool next = !screen.clock().amPm();
      screen.onAmPmChanged(next);
      settings::mutableConfig().ampm = next;
      settings::save();

      UiCommand cmd{};
      cmd.type = UiCommandType::PublishAmPm;
      strlcpy(cmd.payload, next ? "ON" : "OFF", sizeof(cmd.payload));
      net::sendCommand(cmd);
      break;
    }

    case WidgetId::Scene1:
    case WidgetId::Scene2:
    case WidgetId::Scene3:
    case WidgetId::Scene4:
      audio::play(audio::Sound::Click);
      onSceneAction(static_cast<uint8_t>(id) - static_cast<uint8_t>(WidgetId::Scene1), longPress);
      break;

    default:
      break;
  }
}

// Aviso discreto del estado de ETS2 mientras manda el escritorio. Sin esto, el
// dia que cambie la IP del PC el tablero desaparece y no hay forma de saber si
// el problema es la red, el servidor o el juego.
void announceLink(LinkState l) {
  if (modes.mode() != AppMode::Calendar) return;
  switch (l) {
    case LinkState::Driving:
    case LinkState::Paused:
      screen.status().set("ETS2 en marcha", StatusLevel::Ok, 2500);
      break;
    case LinkState::ServerDown:
      screen.status().set("ETS2: sin servidor", StatusLevel::Warning, 4000);
      break;
    case LinkState::GameOff:
      screen.status().set("ETS2 cerrado", StatusLevel::Info, 2500);
      break;
    default:
      break;
  }
}

void handleNetEvent(const NetEvent& ev) {
  switch (ev.type) {
    case NetEventType::WifiStatus:
      if (ev.connected) {
        screen.status().set("WiFi ok", StatusLevel::Ok, 2500);
      } else {
        screen.status().set(ev.text, StatusLevel::Warning);
      }
      break;

    case NetEventType::Portal:
      screen.status().set(ev.text, StatusLevel::Warning);
      break;

    case NetEventType::MqttStatus:
      if (ev.connected) {
        screen.status().set("broker ok", StatusLevel::Ok, 2000);
      } else {
        screen.status().set(ev.text, StatusLevel::Warning);
      }
      break;

    case NetEventType::TimeSynced:
      screen.status().set("hora sincronizada", StatusLevel::Ok, 2000);
      break;

    case NetEventType::Climate:
      screen.onClimate(ev.temperature, ev.humidity);
      break;

    case NetEventType::HolidaysUpdated:
      if (holidays::set(ev.countryIndex, ev.holidays)) {
        screen.onHolidaysChanged();
        // Se agrupa el guardado: los 3 paises suelen llegar seguidos y NVS no
        // deberia escribirse tres veces.
        holidaysDirty = true;
        holidaysSaveAt = millis() + 3000;
      }
      break;

    case NetEventType::ScenesUpdated:
      if (scenes::set(ev.scenes)) {
        // Un juego nuevo renumera los huecos: una cuenta atras en marcha
        // acabaria publicando el valor que hubiera caido ahora en su sitio.
        scenetimers::cancelAll();
        screen.onScenesChanged();
      }
      break;

    case NetEventType::ThemeCommand:
      applyTheme(ev.theme);
      break;

    case NetEventType::AmPmCommand:
      screen.onAmPmChanged(ev.ampm);
      settings::mutableConfig().ampm = ev.ampm;
      settings::save();
      break;

    case NetEventType::ScenePublishResult:
      screen.onSceneResult(ev.sceneIndex, ev.ok);
      if (!ev.ok) screen.status().set("no se pudo enviar", StatusLevel::Error, 2500);
      break;

    case NetEventType::Link:
      linkState = ev.link;
      announceLink(ev.link);
      break;

    case NetEventType::DashConfig:
      dashcfg::setHost(ev.host);
      dashcfg::setPort(ev.port);
      break;

    case NetEventType::Message:
      Serial.printf("[ui] %s\n", ev.text);
      break;
  }
}

// ---------------------------------------------------------------------------
// Entrada
// ---------------------------------------------------------------------------

void onKeyEvent(KeyButton::Event ev) {
  if (ev == KeyButton::Event::None) return;

  audio::play(audio::Sound::Page);
  if (modes.mode() == AppMode::Settings) {
    // Corta o larga: con Ajustes abierta, el boton es "volver".
    closeSettings();
    return;
  }
  if (ev == KeyButton::Event::ShortPress) {
    // Calendario -> Tablero -> Deck. Congela el automatismo hasta que el
    // enlace cambie de verdad (ver ModeManager.h).
    modes.cycle(linkState);
  } else {
    // Pulsacion larga: Ajustes, encima de la pantalla actual. Lo que hacia
    // antes (ir a hoy, pagina siguiente, inicio de la Deck) ya lo hacen los
    // encoders.
    modes.toggleSettings();
  }
  enterMode(modes.mode());
}

// Encoders.
//   - Con la Deck a la vista: lo que diga la pagina actual (deck.json). Por
//     defecto, el 1 es el volumen del PC y el 2 pasa paginas.
//   - En las demas pantallas, fijo: el 1 es el volumen del PC (pulsar =
//     silencio) y el 2 navega: calendario por meses (pulsar = hoy), tablero
//     por paginas.
void onEncoderEvent(const encoders::Event& ev) {
  if (modes.mode() == AppMode::Settings) {
    settingsScreen.onEncoder(ev.id, ev.steps, ev.pressed);
    return;
  }
  if (modes.mode() == AppMode::Deck) {
    deckScreen.onEncoder(ev.id, ev.steps, ev.pressed);
    return;
  }
  if (ev.id == 0) {
    if (ev.steps != 0) {
      usbhid::tapMedia(ev.steps > 0 ? usbhid::media::VolumeUp : usbhid::media::VolumeDown);
    } else if (ev.pressed) {
      usbhid::tapMedia(usbhid::media::Mute);
    }
    return;
  }

  switch (modes.mode()) {
    case AppMode::Calendar:
      if (ev.steps > 0) screen.calendar().nextMonth();
      if (ev.steps < 0) screen.calendar().prevMonth();
      if (ev.pressed) screen.calendar().goToToday();
      break;
    case AppMode::Dashboard:
      if (ev.steps > 0) dashboard.nextPage();
      if (ev.steps < 0) dashboard.prevPage();
      break;
    case AppMode::Deck:  // atendido arriba
    case AppMode::Settings:
      break;
  }
}

void slowPoll() {
  // Sensor de luz y boton fisico: 100 ms es de sobra y deja el bucle libre.
  if (lightSensor.update()) {
    if (theme::isAutomatic() &&
        theme::setActive(lightSensor.isDark() ? ThemeId::Dark : ThemeId::Light)) {
      Serial.printf("[tema] automatico -> %s (%.0f mV)\n",
                    lightSensor.isDark() ? "oscuro" : "claro", lightSensor.millivolts());
      redrawThemed();
    }
    // Rampa lenta: el sensor ya viene suavizado, esto solo evita escalones.
    Backlight::fadeTo(targetBrightness(), 800);
  }

  onKeyEvent(key.update());

  if (holidaysDirty && millis() >= holidaysSaveAt) {
    holidaysDirty = false;
    holidays::save();
    Serial.println("[holidays] guardados en NVS");
  }
}

#ifdef SCREEN_DUMP
// Ordenes propias, encadenadas al poll() de devdump (que drena el puerto).
//
// 'd' vuelca la telemetria por serie. Hace falta porque screenshot.py tarda
// 27 s en leer la pantalla fila a fila: sirve para verificar maquetacion
// estatica, pero con datos en vivo lo que sale es un barrido temporal inutil.
void onSerialCommand(int ch) {
  switch (ch) {
    case 'n': dashboard.nextPage(); break;
    case 'p': dashboard.prevPage(); break;
    case 'm':
      modes.cycle(linkState);
      enterMode(modes.mode());
      break;
    case 'r': {
      static bool trace = false;
      trace = !trace;
      touch::setTrace(trace);
      Serial.printf("[touch] traza %s\n", trace ? "ON" : "OFF");
      break;
    }
    case 'l':
      Serial.printf("[luz] %.0f mV (x%.2f = %.0f mV) | nivel %.2f | %s | brillo %u%%\n",
                    lightSensor.millivolts(), LightSensor::gainOf(settings::config().lightGain),
                    lightSensor.effectiveMillivolts(), lightSensor.level(),
                    lightSensor.isDark() ? "oscuro" : "claro", targetBrightness());
      break;
    case 'a':
      audio::play(audio::Sound::Test);
      break;
    case 'A':
      audio::dump();
      break;
    case 'e':
      encoders::dump();
      break;
    case 'o':
      audio::swapDataPin();
      audio::play(audio::Sound::Test);
      break;
    case 'v': {
      // 0 -> 25 -> 50 -> 75 -> 100 -> 0. Se guarda en NVS.
      const uint8_t v = audio::volume() >= 100 ? 0 : uint8_t((audio::volume() / 25 + 1) * 25);
      audio::setVolume(v);
      settings::mutableConfig().volume = v;
      settings::save();
      Serial.printf("[audio] volumen %u%%\n", v);
      audio::play(audio::Sound::Click);
      break;
    }
    case 'g': {
      const uint8_t g = (display::gamma() + 1) % display::gammaCount();
      display::setGamma(g);
      Serial.printf("[panel] gamma %u = %s\n", g, display::gammaName(g));
      break;
    }
    case 'i':
      i2c::scan();
      break;
    case 'x':
      touch::dump(6000);
      break;
    case 'd': {
      char gear[4];
      Serial.printf(
          "[tel] %3u km/h | CC %3u | LIM %3u | %5u/%u rpm | marcha %-2s | comb %3u%% autonomia %4u"
          " | ruta %4u km ETA %3u min | %c%c aire%c%c luz%c%c%c freno%c baliza%c mano%c | %s\n",
          telemetry.speed, telemetry.cruise, telemetry.limit, telemetry.rpm,
          telemetry.rpmMax ? telemetry.rpmMax : defaults::kDefaultRpmMax,
          gearLabel(telemetry.gear, gear, sizeof(gear)), telemetry.fuelPct, telemetry.fuelRange,
          telemetry.etaDist, telemetry.etaMin == kNoValue ? 0 : telemetry.etaMin,
          telemetry.blinkLeft ? '<' : '.', telemetry.blinkRight ? '>' : '.',
          telemetry.airWarn ? 'W' : '.', telemetry.airEmerg ? 'E' : '.',
          telemetry.parkingLight ? 'p' : '.', telemetry.lowBeam ? 'L' : '.',
          telemetry.highBeam ? 'H' : '.', telemetry.brakeLights ? 'B' : '.',
          telemetry.beacon ? 'b' : '.', telemetry.parkBrake ? 'P' : '.', telemetry.truck);
      break;
    }
    default: break;
  }
}
#endif

}  // namespace

void setup() {
  Serial.begin(115200);
#ifdef BOOT_TRACE
  // Diagnostico: no se arranca nada hasta que haya alguien leyendo (hasta 10 s).
  // Si el arranque se cuelga en el primer segundo, sin esta espera el chip se
  // reinicia antes de que Windows abra el puerto y no llega ni una linea.
  for (uint32_t t0 = millis(); !Serial && millis() - t0 < 10000;) delay(10);
  delay(300);
#else
  delay(200);
#endif
  Serial.println("\nStreamDeck");
  Serial.printf("Arduino core %d.%d.%d | CPU %u MHz | flash %u MHz\n", ESP_ARDUINO_VERSION_MAJOR,
                ESP_ARDUINO_VERSION_MINOR, ESP_ARDUINO_VERSION_PATCH, getCpuFrequencyMhz(),
                ESP.getFlashChipSpeed() / 1000000);
  Serial.printf("PSRAM %s, %u B | flash %u MB\n", psramFound() ? "SI" : "NO", ESP.getPsramSize(),
                ESP.getFlashChipSize() / (1024 * 1024));
  heapReport("al arrancar");

  usbhid::begin();    // teclado y multimedia; el USB ya lo arranco el core
  hostlink::begin();  // canal con la app de Windows (HID vendor)

  // El bus I2C antes que nadie: lo usan el tactil, el HTU21D (desde la tarea de
  // red), el codec de audio y el expansor de los encoders.
  BOOT_MARK("i2c");
  i2c::begin();
  i2c::scan();

  BOOT_MARK("boton y luz");
  key.begin(pins::kKey);
  lightSensor.begin(pins::kLightSensor);

  BOOT_MARK("settings");
  settings::begin();
  lightSensor.setGain(settings::config().lightGain, true);
  BOOT_MARK("audio");
  audio::begin(settings::config().volume);
  BOOT_MARK("encoders");
  encoders::begin();
  dashcfg::begin();

  // Mantener el boton fisico al arrancar fuerza el portal de configuracion.
  const bool forcePortal = key.isPressed();
  if (forcePortal) Serial.println("[boot] boton pulsado: se forzara el portal");

  BOOT_MARK("display");
  display::begin();
  BOOT_MARK("backlight");
  Backlight::begin(0);  // apagada: no se ve la basura del panel al inicializar

  // El sprite se reserva ANTES de levantar la red: es cuando el heap todavia
  // tiene un bloque contiguo grande.
  BOOT_MARK("canvas");
  if (!canvas.begin()) {
    Serial.println("[boot] FATAL: sin sprite");
    return;
  }
  heapReport("tras canvas.begin");

  if (fonts::bigFontsArePlaceholders()) {
    Serial.println("[fonts] AVISO: fuentes del tablero no generadas, usando rubik-24");
  }

  // Los festivos se cargan de NVS antes del primer pintado: el calendario sale
  // ya con ellos aunque el broker este caido.
  BOOT_MARK("holidays");
  holidays::load();

#ifdef SEED_FIXTURES
  fixtures::seed(telemetry);
  linkState = LinkState::Driving;
#endif

  const int8_t savedTheme = settings::config().theme;
  theme::setAutomatic(savedTheme < 0);
  if (savedTheme < 0) {
    theme::setActive(lightSensor.isDark() ? ThemeId::Dark : ThemeId::Light);
  } else {
    theme::setActive(savedTheme == 0 ? ThemeId::Light : ThemeId::Dark);
  }

  BOOT_MARK("touch");
  touch::begin();
  timeservice::update();

#ifdef SCREEN_DUMP
  devdump::setCommandHook(onSerialCommand);
#endif

  screen.setActionCallback(onWidgetAction);
  screen.clock().setAmPm(settings::config().ampm);

  // Ambas interfaces se inicializan; el gestor decide cual se pinta.
  const uint32_t t0 = millis();
  BOOT_MARK("widgets");
  screen.begin(canvas);
  dashboard.begin(canvas, dashcfg::config().page);
  BOOT_MARK("deck");
  storage::begin();
  deck::load();
  deckScreen.begin(canvas);
  settingsScreen.begin({targetBrightness, lightGain, setLightGain, brightnessManual,
                        setBrightnessManual, manualBrightness, setManualBrightness,
                        closeSettings});

  modes.begin(linkState == LinkState::Driving || linkState == LinkState::Paused);
  BOOT_MARK("primer pintado");
  enterMode(modes.mode());
  Serial.printf("[boot] primer pintado: %u ms | pantalla %s\n", millis() - t0,
                modeName(modes.mode()));

  BOOT_MARK("fade");
  Backlight::fadeTo(targetBrightness(), 400);

#ifndef SEED_FIXTURES
  // La red arranca AL FINAL: la pantalla ya esta viva y respondiendo al tacto
  // mientras WiFiManager hace lo suyo en el otro core.
  BOOT_MARK("red");
  net::begin(forcePortal);
  heapReport("tras arrancar la red");
#else
  (void)forcePortal;
  Serial.println("[boot] modo offline: estado sembrado, sin red");
#endif
}

void loop() {
#ifdef SCREEN_DUMP
  devdump::poll();
#endif

  Backlight::tick();

  const uint32_t now = millis();

  if (now - lastTouchPoll >= touch::kPollIntervalMs) {
    lastTouchPoll = now;
    const touch::Sample s = touch::poll();
    switch (modes.mode()) {
      case AppMode::Dashboard:
        if (s.event == touch::Event::Down) dashboard.onTouchDown(s.x, s.y);
        break;
      case AppMode::Calendar:
        if (s.event == touch::Event::Down) screen.onTouchDown(s.x, s.y);
        if (s.event == touch::Event::Up) screen.onTouchUp();
        break;
      case AppMode::Deck:
        if (s.event == touch::Event::Down) deckScreen.onTouchDown(s.x, s.y);
        if (s.event == touch::Event::Up) deckScreen.onTouchUp();
        break;
      case AppMode::Settings:
        if (s.event == touch::Event::Down) settingsScreen.onTouchDown(s.x, s.y);
        if (s.event == touch::Event::Move) settingsScreen.onTouchMove(s.x, s.y);
        if (s.event == touch::Event::Up) settingsScreen.onTouchUp();
        break;
    }
  }

  hostlink::poll();
  if (hostlink::takeReload()) {
    // La app subio una configuracion nueva: se repinta en el siguiente tick
    // si la Deck esta a la vista, y al entrar en ella si no.
    deckScreen.onConfigReloaded();
  }

  encoders::Event encEv;
  while (encoders::poll(&encEv)) {
#ifdef SCREEN_DUMP
    Serial.printf("[enc] %u %s\n", encEv.id,
                  encEv.steps > 0 ? "+1" : encEv.steps < 0 ? "-1" : encEv.pressed ? "pulsado" : "soltado");
#endif
    onEncoderEvent(encEv);
  }

#ifdef SEED_FIXTURES
  telemetry.stamp = now;  // sin esto el estado sembrado se declara rancio a los 3 s
#else
  NetEvent ev;
  while (net::pollEvent(&ev)) handleNetEvent(ev);

  if (net::takeState(&telemetry)) dashboard.onNewState(telemetry);
#endif

  // Escenas armadas con temporizador. Se mueven en ESTE bucle, no en la tarea de
  // red: una cuenta atras tiene que llegar a cero aunque el broker se haya
  // caido. Si al vencer no hay a quien publicar, el boton lo dice en rojo.
  //
  // Sigue corriendo con el tablero en pantalla: la escena se armo antes de que
  // arrancara el juego y no tiene por que perderse por cambiar de personalidad.
  for (uint8_t fired = scenetimers::tick(now), i = 0; fired != 0; fired >>= 1, ++i) {
    if (fired & 1u) {
      audio::play(audio::Sound::Alert);
      publishScene(i);
    }
  }

  if (now - lastSlowPoll >= 100) {
    lastSlowPoll = now;
    slowPoll();
  }

  // El gestor decide con el enlace; si cambia, la pantalla entera es del otro.
  const bool wasSettings = modes.mode() == AppMode::Settings;
  if (modes.tick(linkState, now)) {
    if (wasSettings) settingsScreen.flush();  // el juego echo a Ajustes: no perder lo girado
    enterMode(modes.mode());
  }

  // Solo tickea la pantalla visible. Las otras conservan su estado y se
  // repintan enteras cuando les toque salir.
  switch (modes.mode()) {
    case AppMode::Dashboard: dashboard.tick(canvas, telemetry, linkState, now); break;
    case AppMode::Calendar: screen.tick(canvas); break;
    case AppMode::Deck: deckScreen.tick(canvas); break;
    case AppMode::Settings: settingsScreen.tick(canvas); break;
  }

  delay(2);
}
