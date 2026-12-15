#include "core/Fonts.h"

#include "assets/fonts/fonts_all.h"

// Las tres fuentes del tablero se generan con tools/ttf2vlw.py y se pasan por
// tools/vlw2h.py. Si todavia no existen, el proyecto compila usando rubik-24 en
// su lugar: la maquetacion del tablero sale pequena pero todo lo demas, incluido
// el escritorio entero, se puede desarrollar y verificar.
#if __has_include("assets/fonts/font_speed_96.h")
#define HAVE_SPEED96 1
#else
#define HAVE_SPEED96 0
#endif
#if __has_include("assets/fonts/font_speed_72.h")
#define HAVE_SPEED72 1
#else
#define HAVE_SPEED72 0
#endif
#if __has_include("assets/fonts/font_gear_48.h")
#define HAVE_GEAR48 1
#else
#define HAVE_GEAR48 0
#endif

namespace fonts {

// Los baselineFix del escritorio vienen de DeskScreenP/src/Configs.h:9-13. Ojo:
// el widget del nombre del dia usaba roboto-24 con ROBOTO_20_CORRECTION (8), no
// con una constante propia.
const FontDef Clock48{Font_RobotoCondensed48, 0, "roboto-condensed-48"};
const FontDef Header24{Font_Rubik24, 8, "rubik-24"};
const FontDef Day24{Font_Roboto24, 8, "roboto-24"};
const FontDef Body20{Font_Rubik20, 6, "rubik-20"};
const FontDef Popup20{Font_Roboto20, 8, "roboto-20"};
const FontDef Body16{Font_Roboto16, 4, "roboto-16"};
const FontDef Tiny8{Font_Rubik8, 3, "rubik-8"};

// baselineFix 0: ttf2vlw.py escribe ascent y descent coherentes con las
// metricas reales de los glifos, asi que los datums verticales de TFT_eSPI ya
// salen bien sin correccion. Las heredadas de MultyDeskV2 si la necesitan.
#if HAVE_SPEED96
const FontDef Speed96{Font_Speed96, 0, "speed-96"};
#else
const FontDef Speed96{Font_Rubik24, 8, "speed-96 (PROVISIONAL: rubik-24)"};
#endif
#if HAVE_SPEED72
const FontDef Speed72{Font_Speed72, 0, "speed-72"};
#else
const FontDef Speed72{Font_Rubik24, 8, "speed-72 (PROVISIONAL: rubik-24)"};
#endif
#if HAVE_GEAR48
const FontDef Gear48{Font_Gear48, 0, "gear-48"};
#else
const FontDef Gear48{Font_Rubik24, 8, "gear-48 (PROVISIONAL: rubik-24)"};
#endif

// Mismos .vlw que Header24 / Body20 / Body16, con nombre propio del tablero.
const FontDef Value24{Font_Rubik24, 8, "rubik-24"};
const FontDef Label20{Font_Rubik20, 6, "rubik-20"};
const FontDef Small16{Font_Roboto16, 4, "roboto-16"};

const FontDef* const All[kCount] = {
    &Clock48, &Header24, &Day24,    &Body20,  &Popup20, &Body16, &Tiny8,
    &Speed96, &Speed72,  &Gear48,   &Value24, &Label20, &Small16,
};

bool bigFontsArePlaceholders() { return !(HAVE_SPEED96 && HAVE_SPEED72 && HAVE_GEAR48); }

}  // namespace fonts
