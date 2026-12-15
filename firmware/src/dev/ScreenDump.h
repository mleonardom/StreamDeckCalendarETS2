// Volcado del framebuffer por serie, para verificar el render sin tener la
// pantalla delante. Solo se compila en el entorno de desarrollo.
//
// El ST7796 admite lectura por SPI (SPI_READ_FREQUENCY 20 MHz, TFT_MISO=12), asi
// que se puede recuperar lo que hay pintado con readRect().
//
// AVISO IMPORTANTE, medido con testPattern() en esta placa: el volcado es fiel
// en GEOMETRIA pero NO en COLOR. Solo el negro y el blanco sobreviven al viaje
// de vuelta; los colores puros vuelven transformados (0xF800 -> 0x00FC,
// 0x07E0 -> 0xF007, 0x001F -> 0x1F00). El camino de lectura del panel no
// entrega el mismo formato de pixel que asume readRect(). Sirve para comprobar
// posiciones, tamanos, recortes y texto; NO para juzgar la paleta.
#pragma once

#include <Arduino.h>

namespace devdump {

// Escucha la orden 'S' por serie y vuelca la pantalla. Llamar desde loop().
void poll();

// poll() drena el puerto serie entero, asi que las ordenes propias de la
// aplicacion tienen que registrarse aqui o se pierden.
using CommandHook = void (*)(int ch);
void setCommandHook(CommandHook hook);

// Vuelca ya. Formato: cabecera ASCII "DUMP <w> <h>\n", luego w*h uint16
// RGB565 en big-endian, y "\nENDDUMP\n".
void dumpScreen();

// Pinta una tira de colores conocidos y vuelca, para calibrar la fidelidad de
// color de readRect() en este panel.
void testPattern();

}  // namespace devdump
