// Paleta de la interfaz.
//
// El proyecto anterior resolvia esto con una jerarquia de clases virtuales y un
// `new DisplayThemeDark()` en cada cambio de tema, sin delete nunca (fuga
// permanente por cada toggle). Aqui son dos structs POD constantes en flash y
// un puntero al activo: cero asignaciones, y el acceso a un color es una lectura
// de campo en vez de una llamada virtual.
#pragma once

#include <Arduino.h>

struct Theme {
  // Generales
  uint16_t background;
  uint16_t secondaryBackground;
  uint16_t foreground;
  uint16_t secondaryForeground;
  uint16_t info;
  uint16_t warning;
  uint16_t error;

  // Calendario
  uint16_t calendarLine;
  uint16_t calendarBackground;
  uint16_t calendarLugBackground;
  uint16_t calendarLugBorder;
  uint16_t calendarHeaderForeground;
  uint16_t calendarHeaderBackground;
  uint16_t calendarActiveDay;
  uint16_t calendarInactiveDay;
  uint16_t calendarSunday;
  uint16_t calendarHolidayDay;  // color del numero para el pais 0
  uint16_t currentDayCircle;
  uint16_t calendarLegendTitle;
  uint16_t calendarLegendLabel;
  uint16_t weekDayLabel;
  uint16_t sundayWeekDayLabel;

  // Reloj y dia
  uint16_t clockForeground;
  uint16_t ampmForeground;
  uint16_t weekDayForeground;

  // Clima
  uint16_t temperatureForeground;
  uint16_t humidityForeground;

  // Botones
  uint16_t themeButtonBackground;
  uint16_t themeButtonBorder;
  uint16_t buttonsForeground;
  uint16_t sceneBorder[4];
  uint16_t sceneBackground[4];

  // Iconos (variante clara/oscura)
  const uint16_t* iconDarkMode;
  const uint16_t* iconLightMode;
  const uint16_t* iconRoutine;
  const uint16_t* iconThermostat;
  const uint16_t* iconWaterDrop;
};

enum class ThemeId : uint8_t { Light = 0, Dark = 1 };

namespace theme {

extern const Theme kLight;
extern const Theme kDark;

// Tema activo. Se lee muchisimo durante el render, asi que es una referencia
// directa y no una llamada.
const Theme& active();
ThemeId activeId();

// Devuelve true si el tema cambio de verdad (para marcar todo dirty).
bool setActive(ThemeId id);

// Modo automatico: el LDR decide. Es estado de UI, no del tema en si.
bool isAutomatic();
void setAutomatic(bool on);

}  // namespace theme
