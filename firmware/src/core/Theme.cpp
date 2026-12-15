#include "core/Theme.h"

#include <TFT_eSPI.h>

#include "ui/assets/Icons.h"

namespace {

// Paleta base, portada de DeskScreenP/src/DisplayThemeAbstract.h:11-17.
constexpr uint16_t C_BLACK = 0x2104;
constexpr uint16_t C_WHITE = 0xEF5D;
constexpr uint16_t C_DARKGRAY = 0x7BCF;
constexpr uint16_t C_LIGHTGREY = 0xC638;
constexpr uint16_t C_CYAN = 0x75B9;
constexpr uint16_t C_ORANGE = 0xEC29;

ThemeId g_activeId = ThemeId::Dark;
const Theme* g_active = nullptr;
bool g_automatic = true;

}  // namespace

namespace theme {

const Theme kLight = {
    /* background              */ TFT_WHITE,
    /* secondaryBackground     */ TFT_LIGHTGREY,
    /* foreground              */ TFT_BLACK,
    /* secondaryForeground     */ 0x632C,
    /* info                    */ TFT_CYAN,
    /* warning                 */ TFT_ORANGE,
    /* error                   */ TFT_RED,

    /* calendarLine            */ 0xBDF7,
    /* calendarBackground      */ 0xCE9A,
    /* calendarLugBackground   */ C_BLACK,
    /* calendarLugBorder       */ TFT_WHITE,
    /* calendarHeaderForeground*/ TFT_WHITE,
    /* calendarHeaderBackground*/ C_CYAN,
    /* calendarActiveDay       */ 0x4249,
    /* calendarInactiveDay     */ 0x9D13,
    /* calendarSunday          */ C_ORANGE,
    /* calendarHolidayDay      */ C_ORANGE,
    /* currentDayCircle        */ C_ORANGE,
    /* calendarLegendTitle     */ C_DARKGRAY,
    /* calendarLegendLabel     */ C_DARKGRAY,
    /* weekDayLabel            */ C_DARKGRAY,
    /* sundayWeekDayLabel      */ C_ORANGE,

    /* clockForeground         */ C_BLACK,
    /* ampmForeground          */ TFT_DARKGREY,
    /* weekDayForeground       */ C_BLACK,

    /* temperatureForeground   */ C_DARKGRAY,
    /* humidityForeground      */ C_DARKGRAY,

    /* themeButtonBackground   */ TFT_WHITE,
    /* themeButtonBorder       */ C_BLACK,
    /* buttonsForeground       */ TFT_WHITE,
    /* sceneBorder             */ {0xAE1C, 0xEF34, 0xD61B, 0xAF1A},
    /* sceneBackground         */ {0x6436, 0xE5A9, 0x9B77, 0x6E16},

    /* iconDarkMode            */ icons::epd_bitmap_dark_mode_24_Light,
    /* iconLightMode           */ icons::epd_bitmap_light_mode_24_Light,
    /* iconRoutine             */ icons::epd_bitmap_routine_24_Light,
    /* iconThermostat          */ icons::epd_bitmap_thermostat_24_Light,
    /* iconWaterDrop           */ icons::epd_bitmap_water_drop_24_Light,
};

const Theme kDark = {
    /* background              */ TFT_BLACK,
    /* secondaryBackground     */ TFT_DARKGREY,
    /* foreground              */ TFT_WHITE,
    /* secondaryForeground     */ TFT_LIGHTGREY,
    /* info                    */ TFT_CYAN,
    /* warning                 */ TFT_ORANGE,
    /* error                   */ TFT_RED,

    /* calendarLine            */ C_DARKGRAY,
    /* calendarBackground      */ 0x2965,
    /* calendarLugBackground   */ TFT_LIGHTGREY,
    /* calendarLugBorder       */ TFT_BLACK,
    /* calendarHeaderForeground*/ C_WHITE,
    /* calendarHeaderBackground*/ C_CYAN,
    /* calendarActiveDay       */ 0xC659,
    /* calendarInactiveDay     */ C_DARKGRAY,
    /* calendarSunday          */ C_ORANGE,
    /* calendarHolidayDay      */ C_ORANGE,
    /* currentDayCircle        */ C_ORANGE,
    /* calendarLegendTitle     */ C_LIGHTGREY,
    /* calendarLegendLabel     */ C_LIGHTGREY,
    /* weekDayLabel            */ 0xC659,
    /* sundayWeekDayLabel      */ C_ORANGE,

    /* clockForeground         */ C_WHITE,
    /* ampmForeground          */ TFT_LIGHTGREY,
    /* weekDayForeground       */ C_WHITE,

    /* temperatureForeground   */ C_LIGHTGREY,
    /* humidityForeground      */ C_LIGHTGREY,

    /* themeButtonBackground   */ C_BLACK,
    /* themeButtonBorder       */ C_WHITE,
    /* buttonsForeground       */ TFT_WHITE,
    /* sceneBorder             */ {0xAE1C, 0xEF34, 0xD61B, 0xAF1A},
    /* sceneBackground         */ {0x6436, 0xE5A9, 0x9B77, 0x6E16},

    /* iconDarkMode            */ icons::epd_bitmap_dark_mode_24_Dark,
    /* iconLightMode           */ icons::epd_bitmap_light_mode_24_Dark,
    /* iconRoutine             */ icons::epd_bitmap_routine_24_Dark,
    /* iconThermostat          */ icons::epd_bitmap_thermostat_24_Dark,
    /* iconWaterDrop           */ icons::epd_bitmap_water_drop_24_Dark,
};

const Theme& active() { return g_active ? *g_active : kDark; }

ThemeId activeId() { return g_activeId; }

bool setActive(ThemeId id) {
  const Theme* next = (id == ThemeId::Light) ? &kLight : &kDark;
  if (g_active == next) return false;
  g_active = next;
  g_activeId = id;
  return true;
}

bool isAutomatic() { return g_automatic; }
void setAutomatic(bool on) { g_automatic = on; }

}  // namespace theme
