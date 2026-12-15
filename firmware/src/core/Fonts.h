// Registro de fuentes suavizadas residentes en flash.
//
// Las fuentes son arrays PROGMEM y se cargan con loadFont(const uint8_t[]),
// que lee de flash mapeado con pgm_read_byte. La otra variante, loadFont(const
// char*) desde SPIFFS, relee el .vlw byte a byte (~2.800 lecturas VFS de 1 byte
// por carga) y cuesta 40-60 ms cada vez. Por eso este proyecto no monta ningun
// sistema de archivos.
//
// Hay dos juegos porque hay dos personalidades:
//
//   - ESCRITORIO: heredadas de MultyDeskV2. Sus baselineFix estan calibrados
//     contra esas metricas concretas, por eso se copiaron los .vlw originales
//     en vez de regenerarlos.
//   - TABLERO: generadas con tools/ttf2vlw.py desde Bahnschrift (la DIN 1451 de
//     Microsoft, la de las senales de trafico). Subconjuntos estrechos: un
//     digito de 96 px con el ASCII completo pesaria ~340 KB.
#pragma once

#include <Arduino.h>

struct FontDef {
  const uint8_t* data;
  // Correccion vertical de linea base. Se RESTA a la y que se pasa a
  // drawString. Vive junto a la fuente en vez de repetirse en cada widget.
  int8_t baselineFix;
  const char* name;  // solo para logging
};

namespace fonts {

// ---- Escritorio (calendario, reloj, clima, escenas) ------------------------
extern const FontDef Clock48;   // reloj, solo "-0123456789:_"
extern const FontDef Header24;  // cabecera del calendario
extern const FontDef Day24;     // nombre del dia
extern const FontDef Body20;    // temperatura, humedad, segundos, AM/PM
extern const FontDef Popup20;   // mensajes emergentes
extern const FontDef Body16;    // dias del calendario, botones
extern const FontDef Tiny8;     // cabecera de dias, leyenda

// ---- Tablero (velocidad, marcha, etiquetas) --------------------------------
extern const FontDef Speed96;  // velocidad de la pagina digital, ETA de viaje
extern const FontDef Speed72;  // velocidad del arco y de la pagina de viaje
extern const FontDef Gear48;   // caja de marcha

// Estos tres son los mismos .vlw que Header24 / Body20 / Body16. Se declaran
// aparte y no como alias para que cada personalidad nombre sus fuentes por su
// papel, sin que un cambio en una arrastre a la otra por accidente.
extern const FontDef Value24;
extern const FontDef Label20;
extern const FontDef Small16;

constexpr size_t kCount = 13;
extern const FontDef* const All[kCount];

// true si las fuentes grandes del tablero son todavia el sustituto provisional.
bool bigFontsArePlaceholders();

}  // namespace fonts
